#include <RSV/Network/NetworkClient.h>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <vector>

namespace
{
	std::int64_t GetSteadyMilliseconds() noexcept
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	std::string FormatBytes(std::uint64_t bytes)
	{
		std::ostringstream stream;

		if (bytes >= 1024ull * 1024ull)
		{
			stream << std::fixed << std::setprecision(2) << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MB";
		}
		else if (bytes >= 1024ull)
		{
			stream << std::fixed << std::setprecision(1) << (static_cast<double>(bytes) / 1024.0) << " KB";
		}
		else
		{
			stream << bytes << " B";
		}

		return stream.str();
	}
}

rsv::NetworkClient::NetworkClient() = default;

rsv::NetworkClient::~NetworkClient()
{
	Disconnect();
}

bool rsv::NetworkClient::Connect(const std::string& host, std::uint16_t port)
{
	if (m_receiveThread.joinable() || m_heartbeatThread.joinable())
	{
		Disconnect();
	}

	if (!m_winsock.IsInitialized())
	{
		SetState(ConnectionState::Disconnected);
		SetStatus("Could not initialize Winsock");
		return false;
	}

	m_host = host.empty() ? std::string{ "127.0.0.1" } : host;
	m_port = port;
	m_stopRequested.store(false);
	m_reconnectAttempts.store(0);

	std::string error{};
	const bool connected = ConnectSocket(error);

	if (connected)
	{
		SetState(ConnectionState::Connected);
		SetStatus("Connected to " + m_host + ':' + std::to_string(m_port));
	}
	else
	{
		SetState(ConnectionState::Reconnecting);
		SetStatus("Could not reach " + m_host + ':' + std::to_string(m_port) + " (" + error + "), retrying in the background");
	}

	TouchLastReceive();

	m_receiveThread = std::thread{ &NetworkClient::ReceiveLoop, this };
	m_heartbeatThread = std::thread{ &NetworkClient::HeartbeatLoop, this };

	return connected;
}

void rsv::NetworkClient::Disconnect()
{
	m_stopRequested.store(true);
	m_wakeUp.notify_all();

	ShutdownSocket();

	if (m_receiveThread.joinable())
	{
		m_receiveThread.join();
	}

	if (m_heartbeatThread.joinable())
	{
		m_heartbeatThread.join();
	}

	CloseSocket();

	{
		const std::lock_guard<std::mutex> lock{ m_scenesMutex };
		for (auto& download : m_downloads)
		{
			download.second->MarkCancelled();
		}

		m_downloads.clear();
		m_sceneRestarts.clear();
	}

	SetState(ConnectionState::Disconnected);
	SetStatus("Disconnected");
}

void rsv::NetworkClient::RequestScene(ui32 sceneId)
{
	if (m_state.load() != ConnectionState::Connected)
	{
		SetStatus("Cannot request scene " + std::to_string(sceneId) + ": not connected");
		return;
	}

	{
		const std::lock_guard<std::mutex> lock{ m_scenesMutex };
		m_completedScenes.erase(sceneId);
		m_sceneRestarts.erase(sceneId);

		const auto found = m_downloads.find(sceneId);
		if (found != m_downloads.end())
		{
			found->second->Reset();
		}
		else
		{
			m_downloads.emplace(sceneId, std::make_shared<SceneDownloadBuffer>(sceneId));
		}
	}

	if (!SendPacket(net::MessageType::REQ_LOAD_SCENE, sceneId))
	{
		SetStatus("Could not request scene " + std::to_string(sceneId) + ", connection lost");
		HandleConnectionLost("scene request failed");
		return;
	}

	SetStatus("Requested scene " + std::to_string(sceneId));
}

void rsv::NetworkClient::CancelAndUnloadScene(ui32 sceneId)
{
	{
		const std::lock_guard<std::mutex> lock{ m_scenesMutex };

		const auto found = m_downloads.find(sceneId);
		if (found != m_downloads.end())
		{
			found->second->MarkCancelled();
			m_downloads.erase(found);
		}

		m_completedScenes.erase(sceneId);
		m_sceneRestarts.erase(sceneId);
	}

	if (m_state.load() == ConnectionState::Connected)
	{
		SendPacket(net::MessageType::REQ_CANCEL_SCENE, sceneId);
	}

	SetStatus("Cancelled and unloaded scene " + std::to_string(sceneId));
}

rsv::f32 rsv::NetworkClient::GetSceneProgress(ui32 sceneId) const
{
	const std::lock_guard<std::mutex> lock{ m_scenesMutex };

	if (m_completedScenes.find(sceneId) != m_completedScenes.end())
	{
		return 1.0f;
	}

	const auto found = m_downloads.find(sceneId);
	return found != m_downloads.end() ? found->second->GetProgress() : 0.0f;
}

bool rsv::NetworkClient::IsSceneDownloaded(ui32 sceneId) const
{
	const std::lock_guard<std::mutex> lock{ m_scenesMutex };
	return m_completedScenes.find(sceneId) != m_completedScenes.end();
}

bool rsv::NetworkClient::IsSceneActive(ui32 sceneId) const
{
	const std::lock_guard<std::mutex> lock{ m_scenesMutex };
	return m_downloads.find(sceneId) != m_downloads.end() || m_completedScenes.find(sceneId) != m_completedScenes.end();
}

std::optional<rsv::DownloadedScene> rsv::NetworkClient::ConsumeDownloadedScene(ui32 sceneId)
{
	std::optional<DownloadedScene> scene{};

	const std::lock_guard<std::mutex> lock{ m_scenesMutex };
	const auto found = m_completedScenes.find(sceneId);
	if (found != m_completedScenes.end())
	{
		scene = std::move(found->second);
		m_completedScenes.erase(found);
	}

	return scene;
}

rsv::ConnectionState rsv::NetworkClient::GetConnectionState() const noexcept
{
	return m_state.load();
}

bool rsv::NetworkClient::IsConnected() const noexcept
{
	return m_state.load() == ConnectionState::Connected;
}

std::string rsv::NetworkClient::GetStatusMessage() const
{
	const std::lock_guard<std::mutex> lock{ m_statusMutex };
	return m_statusMessage;
}

bool rsv::NetworkClient::ConnectSocket(std::string& errorMessage)
{
	net::SocketHandle socket = net::SocketUtils::CreateTcpSocket();
	if (!socket.IsValid())
	{
		errorMessage = net::SocketUtils::GetLastErrorMessage();
		return false;
	}

	addrinfo hints{};
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_protocol = IPPROTO_TCP;

	const std::string portText = std::to_string(m_port);
	addrinfo* result = nullptr;
	if (getaddrinfo(m_host.c_str(), portText.c_str(), &hints, &result) != 0 || result == nullptr)
	{
		errorMessage = "could not resolve host " + m_host;
		return false;
	}

	const int connectResult = connect(socket.Get(), result->ai_addr, static_cast<int>(result->ai_addrlen));
	freeaddrinfo(result);

	if (connectResult == SOCKET_ERROR)
	{
		errorMessage = net::SocketUtils::GetLastErrorMessage();
		return false;
	}

	net::SocketUtils::SetNoDelay(socket.Get());

	{
		const std::lock_guard<std::mutex> lock{ m_socketMutex };
		m_socket = std::move(socket);
	}

	TouchLastReceive();
	return true;
}

void rsv::NetworkClient::CloseSocket()
{
	const std::lock_guard<std::mutex> lock{ m_socketMutex };
	m_socket.Close();
}

void rsv::NetworkClient::ShutdownSocket() noexcept
{
	const std::lock_guard<std::mutex> lock{ m_socketMutex };
	m_socket.Shutdown(SD_BOTH);
}

SOCKET rsv::NetworkClient::SnapshotSocket() const
{
	const std::lock_guard<std::mutex> lock{ m_socketMutex };
	return m_socket.Get();
}

void rsv::NetworkClient::ReceiveLoop()
{
	while (!m_stopRequested.load())
	{
		if (m_state.load() != ConnectionState::Connected)
		{
			TryReconnect();
			continue;
		}

		ReadPacket();
	}
}

void rsv::NetworkClient::ReadPacket()
{
	const SOCKET socket = SnapshotSocket();
	if (socket == INVALID_SOCKET)
	{
		if (!m_stopRequested.load())
		{
			HandleConnectionLost("socket closed");
		}
		return;
	}

	net::PacketHeader header{};
	const net::IoStatus headerStatus = net::SocketUtils::RecvAll(socket, &header, sizeof header, 1);

	if (headerStatus == net::IoStatus::Timeout)
	{
		//Idle, the heartbeat thread decides whether the server is really gone.
		return;
	}

	if (headerStatus != net::IoStatus::Ok)
	{
		if (!m_stopRequested.load())
		{
			HandleConnectionLost("receive failed");
		}
		return;
	}

	if (!net::IsValidHeader(header) || !net::IsValidMessageType(header.type))
	{
		HandleConnectionLost("protocol error (bad header)");
		return;
	}

	if (header.payloadSize > net::MaxPacketPayloadSize)
	{
		HandleConnectionLost("protocol error (oversized payload)");
		return;
	}

	std::vector<char> payload(header.payloadSize);
	if (!payload.empty())
	{
		const net::IoStatus payloadStatus = net::SocketUtils::RecvAll(socket, payload.data(), payload.size(), 3);
		if (payloadStatus != net::IoStatus::Ok)
		{
			if (!m_stopRequested.load())
			{
				HandleConnectionLost("receive failed in the middle of a packet");
			}
			return;
		}
	}

	TouchLastReceive();
	HandlePacket(header, payload);
}

void rsv::NetworkClient::HandlePacket(const net::PacketHeader& header, const std::vector<char>& payload)
{
	switch (header.type)
	{
		case net::MessageType::RES_SCENE_MANIFEST:
			HandleManifest(header, payload);
			break;

		case net::MessageType::RES_MODEL_CHUNK:
			HandleChunk(header, payload);
			break;

		case net::MessageType::RES_SCENE_COMPLETE:
			HandleSceneComplete(header);
			break;

		case net::MessageType::PING:
			SendPacket(net::MessageType::PONG, header.sceneId);
			break;

		case net::MessageType::PONG:
			//Liveness is tracked by the receive timestamp.
			break;

		default:
			break;
	}
}

void rsv::NetworkClient::HandleManifest(const net::PacketHeader& header, const std::vector<char>& payload)
{
	if (payload.size() < sizeof(net::SceneManifestHeader))
	{
		SetStatus("Scene " + std::to_string(header.sceneId) + ": malformed manifest");
		return;
	}

	net::SceneManifestHeader manifest{};
	std::memcpy(&manifest, payload.data(), sizeof manifest);

	const std::size_t expectedSize = sizeof(net::SceneManifestHeader)
		+ static_cast<std::size_t>(manifest.objectCount) * sizeof(net::SceneObjectDesc);

	if (manifest.objectCount > net::MaxSceneObjects || payload.size() < expectedSize)
	{
		SetStatus("Scene " + std::to_string(header.sceneId) + ": manifest rejected");
		return;
	}

	std::vector<net::SceneObjectDesc> objects(manifest.objectCount);
	if (!objects.empty())
	{
		std::memcpy(objects.data(), payload.data() + sizeof(net::SceneManifestHeader), objects.size() * sizeof(net::SceneObjectDesc));
	}

	const std::shared_ptr<SceneDownloadBuffer> buffer = FindDownload(header.sceneId);
	if (!buffer)
	{
		//The scene was cancelled or unloaded while the server was still answering, stop the stream.
		SendPacket(net::MessageType::REQ_CANCEL_SCENE, header.sceneId);
		SetStatus("Ignored a manifest for unloaded scene " + std::to_string(header.sceneId));
		return;
	}

	if (objects.empty())
	{
		//The server does not know this scene, report it as unavailable instead of "downloaded".
		{
			const std::lock_guard<std::mutex> lock{ m_scenesMutex };
			m_downloads.erase(header.sceneId);
		}

		SetStatus("Scene " + std::to_string(header.sceneId) + ": the server has no models for it");
		return;
	}

	if (!buffer->Begin(manifest, objects))
	{
		//A hostile or broken server sent sizes we refuse to allocate.
		{
			const std::lock_guard<std::mutex> lock{ m_scenesMutex };
			m_downloads.erase(header.sceneId);
		}

		SendPacket(net::MessageType::REQ_CANCEL_SCENE, header.sceneId);
		SetStatus("Scene " + std::to_string(header.sceneId) + ": manifest sizes rejected");
		return;
	}

	std::ostringstream stream;
	stream << "Scene " << header.sceneId << ": " << objects.size() << " models, " << FormatBytes(manifest.totalBytes) << " incoming";
	SetStatus(stream.str());
}

void rsv::NetworkClient::HandleChunk(const net::PacketHeader& header, const std::vector<char>& payload)
{
	if (payload.size() < sizeof(net::ModelChunkHeader))
	{
		SetStatus("Discarded a malformed model chunk");
		return;
	}

	net::ModelChunkHeader chunk{};
	std::memcpy(&chunk, payload.data(), sizeof chunk);

	const std::size_t dataSize = payload.size() - sizeof(net::ModelChunkHeader);
	if (chunk.chunkSize != dataSize || dataSize > net::ModelChunkDataSize)
	{
		SetStatus("Discarded a malformed model chunk");
		return;
	}

	const std::shared_ptr<SceneDownloadBuffer> buffer = FindDownload(header.sceneId);
	if (!buffer)
	{
		//Cancelled mid stream, the remaining chunks are expected and simply dropped.
		return;
	}

	const SceneDownloadBuffer::ChunkResult result = buffer->WriteChunk(
		chunk.objectIndex,
		chunk.chunkOffset,
		payload.data() + sizeof(net::ModelChunkHeader),
		static_cast<ui32>(dataSize));

	if (result == SceneDownloadBuffer::ChunkResult::Invalid)
	{
		SetStatus("Scene " + std::to_string(header.sceneId) + ": rejected an out of range chunk");
	}
}

void rsv::NetworkClient::HandleSceneComplete(const net::PacketHeader& header)
{
	const std::shared_ptr<SceneDownloadBuffer> buffer = FindDownload(header.sceneId);
	if (!buffer)
	{
		return;
	}

	if (!buffer->IsComplete())
	{
		ui32 restarts = 0;
		{
			const std::lock_guard<std::mutex> lock{ m_scenesMutex };
			restarts = ++m_sceneRestarts[header.sceneId];
		}

		std::ostringstream stream;
		stream << "Scene " << header.sceneId << ": incomplete (" << static_cast<int>(buffer->GetProgress() * 100.0f) << "%)";

		if (restarts > MaxSceneRestarts)
		{
			{
				const std::lock_guard<std::mutex> lock{ m_scenesMutex };
				m_downloads.erase(header.sceneId);
				m_sceneRestarts.erase(header.sceneId);
			}

			stream << ", giving up";
			SetStatus(stream.str());
			return;
		}

		buffer->Reset();
		SendPacket(net::MessageType::REQ_LOAD_SCENE, header.sceneId);

		stream << ", requesting the stream again";
		SetStatus(stream.str());
		return;
	}

	DownloadedScene scene = buffer->TakeScene();
	const std::size_t modelCount = scene.models.size();
	const std::uint64_t totalBytes = scene.totalBytes;

	{
		const std::lock_guard<std::mutex> lock{ m_scenesMutex };
		m_downloads.erase(header.sceneId);
		m_sceneRestarts.erase(header.sceneId);
		m_completedScenes.insert_or_assign(header.sceneId, std::move(scene));
	}

	std::ostringstream stream;
	stream << "Scene " << header.sceneId << " ready: " << modelCount << " models, " << FormatBytes(totalBytes);
	SetStatus(stream.str());
}

void rsv::NetworkClient::HandleConnectionLost(const std::string& reason)
{
	if (m_stopRequested.load())
	{
		return;
	}

	if (m_state.exchange(ConnectionState::Reconnecting) == ConnectionState::Reconnecting)
	{
		return;
	}

	SetStatus("Connection lost (" + reason + "), reconnecting");
	ShutdownSocket();
}

bool rsv::NetworkClient::TryReconnect()
{
	CloseSocket();

	if (m_stopRequested.load())
	{
		return false;
	}

	const ui32 attempt = m_reconnectAttempts.load();

	//500 ms, 1 s, 2 s and 4 s from then on.
	ui32 delayMs = 500u;
	for (ui32 step = 0; step < attempt && delayMs < 4000u; step++)
	{
		delayMs *= 2u;
	}

	if (delayMs > 4000u)
	{
		delayMs = 4000u;
	}

	{
		std::ostringstream stream;
		stream << "Reconnecting to " << m_host << ':' << m_port << " in " << delayMs << " ms";
		SetStatus(stream.str());
	}

	if (!SleepInterruptible(std::chrono::milliseconds{ delayMs }) || m_stopRequested.load())
	{
		return false;
	}

	m_reconnectAttempts.fetch_add(1);

	std::string error{};
	if (!ConnectSocket(error))
	{
		std::ostringstream stream;
		stream << "Reconnect attempt " << (attempt + 1) << " failed (" << error << ')';
		SetStatus(stream.str());
		return false;
	}

	m_reconnectAttempts.store(0);
	SetState(ConnectionState::Connected);
	TouchLastReceive();

	{
		std::ostringstream stream;
		stream << "Reconnected to " << m_host << ':' << m_port;
		SetStatus(stream.str());
	}

	RequestInflightScenes();
	return true;
}

void rsv::NetworkClient::RequestInflightScenes()
{
	std::vector<ui32> pending{};

	{
		const std::lock_guard<std::mutex> lock{ m_scenesMutex };
		for (const auto& [sceneId, buffer] : m_downloads)
		{
			if (buffer->IsCancelled())
			{
				continue;
			}

			if (!buffer->IsInitialized())
			{
				//Requested but the manifest never arrived, ask again.
				pending.push_back(sceneId);
				continue;
			}

			const f32 progress = buffer->GetProgress();
			if (progress > 0.0f && progress < 1.0f)
			{
				pending.push_back(sceneId);
			}
		}
	}

	for (ui32 sceneId : pending)
	{
		const std::shared_ptr<SceneDownloadBuffer> buffer = FindDownload(sceneId);
		if (buffer)
		{
			buffer->Reset();
		}

		SendPacket(net::MessageType::REQ_LOAD_SCENE, sceneId);
	}

	if (!pending.empty())
	{
		std::ostringstream stream;
		stream << "Re-requested " << pending.size() << " in flight scene(s)";
		SetStatus(stream.str());
	}
}

bool rsv::NetworkClient::SendPacket(net::MessageType type, ui32 sceneId, const void* payload, ui32 payloadSize)
{
	net::PacketHeader header{};
	header.magic = net::PacketMagic;
	header.type = type;
	header.sceneId = sceneId;
	header.payloadSize = payload != nullptr ? payloadSize : 0;

	const std::lock_guard<std::mutex> lock{ m_socketMutex };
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

void rsv::NetworkClient::HeartbeatLoop()
{
	auto nextPing = std::chrono::steady_clock::now() + HeartbeatInterval;

	while (!m_stopRequested.load())
	{
		SleepInterruptible(std::chrono::milliseconds{ 250 });

		if (m_stopRequested.load())
		{
			break;
		}

		if (m_state.load() != ConnectionState::Connected)
		{
			nextPing = std::chrono::steady_clock::now() + HeartbeatInterval;
			continue;
		}

		const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
		if (now - GetLastReceiveTime() > HeartbeatTimeout)
		{
			HandleConnectionLost("no reply from the server");
			continue;
		}

		if (now >= nextPing)
		{
			if (!SendPacket(net::MessageType::PING, 0))
			{
				HandleConnectionLost("heartbeat send failed");
				continue;
			}

			nextPing = now + HeartbeatInterval;
		}
	}
}

bool rsv::NetworkClient::SleepInterruptible(std::chrono::milliseconds duration)
{
	std::unique_lock<std::mutex> lock{ m_wakeUpMutex };
	m_wakeUp.wait_for(lock, duration, [this] { return m_stopRequested.load(); });

	return !m_stopRequested.load();
}

void rsv::NetworkClient::TouchLastReceive() noexcept
{
	m_lastReceiveMs.store(GetSteadyMilliseconds());
}

std::chrono::steady_clock::time_point rsv::NetworkClient::GetLastReceiveTime() const noexcept
{
	return std::chrono::steady_clock::time_point{ std::chrono::milliseconds{ m_lastReceiveMs.load() } };
}

void rsv::NetworkClient::SetState(ConnectionState state)
{
	m_state.store(state);
}

void rsv::NetworkClient::SetStatus(const std::string& message)
{
	const std::lock_guard<std::mutex> lock{ m_statusMutex };
	m_statusMessage = message;
}

std::shared_ptr<rsv::SceneDownloadBuffer> rsv::NetworkClient::FindDownload(ui32 sceneId) const
{
	const std::lock_guard<std::mutex> lock{ m_scenesMutex };

	const auto found = m_downloads.find(sceneId);
	return found != m_downloads.end() ? found->second : nullptr;
}
