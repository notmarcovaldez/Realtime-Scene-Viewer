#include "ClientSession.h"
#include "SceneServer.h"
#include <algorithm>
#include <cstring>
#include <sstream>

namespace
{
	const char* DescribeIoStatus(rsv::net::IoStatus status)
	{
		switch (status)
		{
			case rsv::net::IoStatus::Ok: return "ok";
			case rsv::net::IoStatus::Timeout: return "timed out";
			case rsv::net::IoStatus::Closed: return "closed by the client";
			default: return "socket error";
		}
	}
}

rsv::server::ClientSession::ClientSession(net::SocketHandle socket, const sockaddr_in& endpoint, std::shared_ptr<const std::vector<SceneDefinition>> scenes) :
	m_socket(std::move(socket)),
	m_label("client " + net::SocketUtils::DescribeEndpoint(endpoint)),
	m_scenes(std::move(scenes))
{
}

rsv::server::ClientSession::~ClientSession()
{
	RequestStop();
	JoinTransfers();
	Join();
}

void rsv::server::ClientSession::Start()
{
	if (m_readerThread.joinable())
	{
		return;
	}

	m_running.store(true);
	m_finished.store(false);

	std::shared_ptr<ClientSession> self = shared_from_this();
	m_readerThread = std::thread{ [self] { self->Run(); } };
}

void rsv::server::ClientSession::RequestStop() noexcept
{
	m_running.store(false);

	//Unblocks a reader parked in recv immediately.
	m_socket.Shutdown(SD_BOTH);
	CancelAllTransfers();
}

void rsv::server::ClientSession::Join()
{
	if (!m_readerThread.joinable())
	{
		return;
	}

	if (m_readerThread.get_id() == std::this_thread::get_id())
	{
		//Only reachable if the last reference is dropped inside Run(), detaching avoids a self join.
		m_readerThread.detach();
		return;
	}

	m_readerThread.join();
}

bool rsv::server::ClientSession::IsFinished() const noexcept
{
	return m_finished.load();
}

const std::string& rsv::server::ClientSession::GetLabel() const noexcept
{
	return m_label;
}

void rsv::server::ClientSession::Run()
{
	while (m_running.load())
	{
		net::PacketHeader header{};
		const net::IoStatus status = net::SocketUtils::RecvAll(m_socket.Get(), &header, sizeof header, IdleTimeoutRetries);

		if (status == net::IoStatus::Timeout)
		{
			LogMessage(m_label + " stopped sending heartbeats, dropping the connection");
			break;
		}

		if (status != net::IoStatus::Ok)
		{
			if (m_running.load())
			{
				LogMessage(m_label + " disconnected (" + DescribeIoStatus(status) + ")");
			}
			break;
		}

		if (!net::IsValidHeader(header) || !net::IsValidMessageType(header.type))
		{
			LogMessage(m_label + " sent a malformed packet, dropping the connection");
			break;
		}

		if (header.payloadSize > net::MaxPacketPayloadSize)
		{
			LogMessage(m_label + " sent an oversized packet, dropping the connection");
			break;
		}

		//Requests carry no payload, drain anything unexpected so the stream stays framed.
		if (header.payloadSize > 0 && !DiscardPayload(header.payloadSize))
		{
			LogMessage(m_label + " failed while draining a packet payload");
			break;
		}

		switch (header.type)
		{
			case net::MessageType::REQ_LOAD_SCENE:
				StartSceneTransfer(header.sceneId);
				break;

			case net::MessageType::REQ_CANCEL_SCENE:
				CancelSceneTransfer(header.sceneId);
				break;

			case net::MessageType::PING:
				SendPacket(net::MessageType::PONG, header.sceneId, nullptr, 0);
				break;

			case net::MessageType::PONG:
				break;

			default:
				LogMessage(m_label + " sent an unexpected " + net::MessageTypeName(header.type));
				break;
		}
	}

	m_running.store(false);
	CancelAllTransfers();
	JoinTransfers();

	LogMessage(m_label + " session closed");
	m_finished.store(true);
}

void rsv::server::ClientSession::StartSceneTransfer(std::uint32_t sceneId)
{
	if (!m_scenes || sceneId >= m_scenes->size())
	{
		LogMessage(m_label + " requested unknown scene " + std::to_string(sceneId) + ", answering with an empty scene");

		net::SceneManifestHeader manifest{};
		manifest.objectCount = 0;
		manifest.totalBytes = 0;

		SendPacket(net::MessageType::RES_SCENE_MANIFEST, sceneId, &manifest, static_cast<std::uint32_t>(sizeof manifest));
		SendPacket(net::MessageType::RES_SCENE_COMPLETE, sceneId, nullptr, 0);
		return;
	}

	//Replacing a stream of the same scene: cancel and join the old worker first, its thread
	//object must never be destroyed while still joinable.
	std::shared_ptr<ActiveTransfer> previous{};
	{
		const std::lock_guard<std::mutex> lock{ m_transfersMutex };
		const auto found = m_transfers.find(sceneId);
		if (found != m_transfers.end())
		{
			previous = found->second;
			m_transfers.erase(found);
		}
	}

	if (previous)
	{
		previous->cancelRequested.store(true);
		previous->wakeUp.notify_all();

		//Join later: blocking here would stop the reader from answering heartbeats.
		if (previous->worker.joinable())
		{
			const std::lock_guard<std::mutex> lock{ m_transfersMutex };
			m_retiredWorkers.push_back(std::move(previous->worker));
		}

		LogMessage(m_label + " restarted scene " + std::to_string(sceneId) + ", the previous stream was stopped");
	}

	auto transfer = std::make_shared<ActiveTransfer>();
	transfer->sceneId = sceneId;

	{
		const std::lock_guard<std::mutex> lock{ m_transfersMutex };
		m_transfers.emplace(sceneId, transfer);
	}

	const std::shared_ptr<const std::vector<SceneDefinition>> scenes = m_scenes;

	LogMessage(m_label + " requested scene " + std::to_string(sceneId) + " (" + std::to_string((*scenes)[sceneId].objects.size()) + " models, " + FormatBytes((*scenes)[sceneId].totalBytes) + ")");

	transfer->worker = std::thread{ [this, transfer, scenes, sceneId] { StreamScene(transfer, (*scenes)[sceneId]); } };
}

void rsv::server::ClientSession::CancelSceneTransfer(std::uint32_t sceneId)
{
	std::shared_ptr<ActiveTransfer> transfer{};
	{
		const std::lock_guard<std::mutex> lock{ m_transfersMutex };
		const auto found = m_transfers.find(sceneId);
		if (found != m_transfers.end())
		{
			transfer = found->second;
		}
	}

	if (!transfer)
	{
		LogMessage(m_label + " cancelled scene " + std::to_string(sceneId) + " but it was not streaming");
		return;
	}

	transfer->cancelRequested.store(true);
	transfer->wakeUp.notify_all();

	LogMessage(m_label + " cancelled scene " + std::to_string(sceneId));
}

void rsv::server::ClientSession::CancelAllTransfers()
{
	std::map<std::uint32_t, std::shared_ptr<ActiveTransfer>> transfers{};
	{
		const std::lock_guard<std::mutex> lock{ m_transfersMutex };
		transfers = m_transfers;
	}

	for (auto& transfer : transfers)
	{
		transfer.second->cancelRequested.store(true);
		transfer.second->wakeUp.notify_all();
	}
}

void rsv::server::ClientSession::JoinTransfers()
{
	std::map<std::uint32_t, std::shared_ptr<ActiveTransfer>> transfers{};
	std::vector<std::thread> retired{};
	{
		const std::lock_guard<std::mutex> lock{ m_transfersMutex };
		transfers.swap(m_transfers);
		retired.swap(m_retiredWorkers);
	}

	for (std::thread& worker : retired)
	{
		if (worker.joinable())
		{
			worker.join();
		}
	}

	for (auto& transfer : transfers)
	{
		transfer.second->cancelRequested.store(true);
		transfer.second->wakeUp.notify_all();

		if (transfer.second->worker.joinable())
		{
			transfer.second->worker.join();
		}
	}
}

void rsv::server::ClientSession::StreamScene(const std::shared_ptr<ActiveTransfer>& transfer, const SceneDefinition& scene)
{
	const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();

	if (IsCancelled(transfer))
	{
		return;
	}

	std::vector<net::SceneObjectDesc> descriptors{};
	descriptors.reserve(scene.objects.size());
	for (const SceneObject& object : scene.objects)
	{
		descriptors.push_back(object.descriptor);
	}

	{
		net::SceneManifestHeader manifest{};
		manifest.objectCount = static_cast<std::uint32_t>(descriptors.size());
		manifest.totalBytes = scene.totalBytes;

		std::vector<char> payload(sizeof manifest + descriptors.size() * sizeof(net::SceneObjectDesc));
		std::memcpy(payload.data(), &manifest, sizeof manifest);
		if (!descriptors.empty())
		{
			std::memcpy(payload.data() + sizeof manifest, descriptors.data(), descriptors.size() * sizeof(net::SceneObjectDesc));
		}

		const bool sent = SendPacket(net::MessageType::RES_SCENE_MANIFEST, scene.sceneId, payload.data(), static_cast<std::uint32_t>(payload.size()));
		if (!sent)
		{
			LogMessage(m_label + " failed to send the scene " + std::to_string(scene.sceneId) + " manifest");
			return;
		}
	}

	std::uint64_t sentBytes = 0;
	int lastMilestone = 0;
	std::vector<char> chunk(sizeof(net::ModelChunkHeader) + net::ModelChunkDataSize);

	for (std::uint32_t objectIndex = 0; objectIndex < static_cast<std::uint32_t>(scene.objects.size()); objectIndex++)
	{
		const SceneObject& object = scene.objects[objectIndex];
		if (!object.bytes)
		{
			continue;
		}

		const std::vector<char>& bytes = *object.bytes;

		for (std::uint64_t offset = 0; offset < bytes.size(); offset += net::ModelChunkDataSize)
		{
			if (IsCancelled(transfer))
			{
				LogMessage(m_label + " stopped scene " + std::to_string(scene.sceneId) + " at " + FormatBytes(sentBytes) + " of " + FormatBytes(scene.totalBytes));
				return;
			}

			const std::uint32_t remaining = static_cast<std::uint32_t>(bytes.size() - offset);
			const std::uint32_t chunkSize = std::min(net::ModelChunkDataSize, remaining);

			net::ModelChunkHeader chunkHeader{};
			chunkHeader.objectIndex = objectIndex;
			chunkHeader.chunkOffset = static_cast<std::uint32_t>(offset);
			chunkHeader.chunkSize = chunkSize;

			std::memcpy(chunk.data(), &chunkHeader, sizeof chunkHeader);
			std::memcpy(chunk.data() + sizeof chunkHeader, bytes.data() + offset, chunkSize);

			if (!SendPacket(net::MessageType::RES_MODEL_CHUNK, scene.sceneId, chunk.data(), static_cast<std::uint32_t>(sizeof chunkHeader + chunkSize)))
			{
				LogMessage(m_label + " failed while streaming scene " + std::to_string(scene.sceneId) + ", dropping the transfer");
				return;
			}

			sentBytes += chunkSize;

			if (scene.totalBytes > 0)
			{
				const int percent = static_cast<int>((sentBytes * 100) / scene.totalBytes);
				if (percent >= lastMilestone + 25)
				{
					lastMilestone = percent - (percent % 25);
					LogMessage(m_label + " scene " + std::to_string(scene.sceneId) + " at " + std::to_string(lastMilestone) + "% (" + FormatBytes(sentBytes) + " of " + FormatBytes(scene.totalBytes) + ")");
				}
			}

			if (!WaitForChunkDelay(transfer))
			{
				LogMessage(m_label + " stopped scene " + std::to_string(scene.sceneId) + " at " + FormatBytes(sentBytes) + " of " + FormatBytes(scene.totalBytes));
				return;
			}
		}
	}

	if (IsCancelled(transfer))
	{
		return;
	}

	if (!SendPacket(net::MessageType::RES_SCENE_COMPLETE, scene.sceneId, nullptr, 0))
	{
		LogMessage(m_label + " failed to finish scene " + std::to_string(scene.sceneId));
		return;
	}

	const std::chrono::milliseconds elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime);
	LogMessage(m_label + " finished scene " + std::to_string(scene.sceneId) + " (" + FormatBytes(sentBytes) + " in " + std::to_string(elapsed.count()) + " ms)");
}

bool rsv::server::ClientSession::SendPacket(net::MessageType type, std::uint32_t sceneId, const void* payload, std::uint32_t payloadSize)
{
	net::PacketHeader header{};
	header.magic = net::PacketMagic;
	header.type = type;
	header.sceneId = sceneId;
	header.payloadSize = payload != nullptr ? payloadSize : 0;

	const std::lock_guard<std::mutex> lock{ m_sendMutex };
	if (!m_socket.IsValid())
	{
		return false;
	}

	if (!net::SocketUtils::SendAll(m_socket.Get(), &header, sizeof header))
	{
		return false;
	}

	if (header.payloadSize > 0)
	{
		return net::SocketUtils::SendAll(m_socket.Get(), payload, header.payloadSize);
	}

	return true;
}

bool rsv::server::ClientSession::WaitForChunkDelay(const std::shared_ptr<ActiveTransfer>& transfer)
{
	std::unique_lock<std::mutex> lock{ transfer->mutex };
	transfer->wakeUp.wait_for(lock, ChunkDelay, [transfer] { return transfer->cancelRequested.load(); });

	return !transfer->cancelRequested.load();
}

bool rsv::server::ClientSession::DiscardPayload(std::uint32_t payloadSize)
{
	std::vector<char> scratch(payloadSize);
	if (scratch.empty())
	{
		return true;
	}

	return net::SocketUtils::RecvAll(m_socket.Get(), scratch.data(), scratch.size(), IdleTimeoutRetries) == net::IoStatus::Ok;
}

bool rsv::server::ClientSession::IsCancelled(const std::shared_ptr<ActiveTransfer>& transfer) const
{
	return transfer->cancelRequested.load() || !m_running.load();
}
