#pragma once
#include "SceneGenerator.h"
#include <RSV/Network/NetworkProtocol.h>
#include <RSV/Network/SocketUtils.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace rsv::server
{
	//One connected TCP client.
	//The reader thread answers PING heartbeats and spawns one worker per scene request.
	//Workers stream 8192 byte RES_MODEL_CHUNK packets 15 ms apart and all write through one send
	//mutex so concurrent scene streams never interleave bytes, only whole packets.
	class ClientSession : public std::enable_shared_from_this<ClientSession>
	{
		public:
			static constexpr std::chrono::milliseconds ChunkDelay{ 15 };
			static constexpr int IdleTimeoutRetries{ 10 };

			ClientSession(net::SocketHandle socket, const sockaddr_in& endpoint, std::shared_ptr<const std::vector<SceneDefinition>> scenes);
			~ClientSession();

			ClientSession(const ClientSession&) = delete;
			ClientSession& operator=(const ClientSession&) = delete;
			ClientSession(ClientSession&&) = delete;
			ClientSession& operator=(ClientSession&&) = delete;

			void Start();
			void RequestStop() noexcept;
			void Join();
			bool IsFinished() const noexcept;
			const std::string& GetLabel() const noexcept;

		private:
			struct ActiveTransfer
			{
				std::uint32_t sceneId{};
				std::atomic<bool> cancelRequested{ false };
				std::mutex mutex{};
				std::condition_variable wakeUp{};
				std::thread worker{};
			};

			void Run();
			void StartSceneTransfer(std::uint32_t sceneId);
			void CancelSceneTransfer(std::uint32_t sceneId);
			void CancelAllTransfers();
			void JoinTransfers();
			void StreamScene(const std::shared_ptr<ActiveTransfer>& transfer, const SceneDefinition& scene);
			bool SendPacket(net::MessageType type, std::uint32_t sceneId, const void* payload, std::uint32_t payloadSize);
			bool WaitForChunkDelay(const std::shared_ptr<ActiveTransfer>& transfer);
			bool DiscardPayload(std::uint32_t payloadSize);
			bool IsCancelled(const std::shared_ptr<ActiveTransfer>& transfer) const;

			net::SocketHandle m_socket{};
			std::string m_label{};
			std::shared_ptr<const std::vector<SceneDefinition>> m_scenes{};
			std::atomic<bool> m_running{ false };
			std::atomic<bool> m_finished{ false };
			std::thread m_readerThread{};
			mutable std::mutex m_sendMutex{};
			mutable std::mutex m_transfersMutex{};
			std::map<std::uint32_t, std::shared_ptr<ActiveTransfer>> m_transfers{};
			std::vector<std::thread> m_retiredWorkers{};
	};
}
