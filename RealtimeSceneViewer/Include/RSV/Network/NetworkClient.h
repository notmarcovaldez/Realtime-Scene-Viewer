#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Network/NetworkProtocol.h>
#include <RSV/Network/NetworkTypes.h>
#include <RSV/Network/SceneDownloadBuffer.h>
#include <RSV/Network/SocketUtils.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace rsv
{
	//Client facade for the scene streaming server.
	//Connect() starts a receive thread and a heartbeat thread. Losing the server is detected by the
	//heartbeat and by receive failures, after which the client reconnects with exponential backoff
	//(500 ms -> 1 s -> 2 s -> 4 s) and re-requests every scene that was still in flight.
	//
	//Typical use:
	//	rsv::NetworkClient client;
	//	client.Connect("127.0.0.1");
	//	client.RequestScene(2);
	//	... client.GetSceneProgress(2) ...
	//	if (client.IsSceneDownloaded(2)) { auto scene = client.ConsumeDownloadedScene(2); }
	class NetworkClient
	{
		public:
			static constexpr std::uint16_t DefaultPort{ 8080 };
			static constexpr std::chrono::milliseconds HeartbeatInterval{ 2000 };
			static constexpr std::chrono::milliseconds HeartbeatTimeout{ 6000 };
			static constexpr std::uint32_t MaxSceneRestarts{ 2 };

			NetworkClient();
			~NetworkClient();

			rsv_disable_copy_and_move(NetworkClient)

		public:
			//Attempts a connection and starts the background threads.
			//Returns true when the first attempt succeeded. When it fails the client keeps the
			//target and retries in the background, GetConnectionState() reports Reconnecting.
			bool Connect(const std::string& host, std::uint16_t port = DefaultPort);
			void Disconnect();

			//Asks the server to stream a scene. Does nothing while the client is not connected.
			void RequestScene(ui32 sceneId);

			//Tells the server to stop streaming and drops every byte received so far.
			void CancelAndUnloadScene(ui32 sceneId);

			//0.0f to 1.0f, 1.0f once the scene finished downloading.
			f32 GetSceneProgress(ui32 sceneId) const;
			bool IsSceneDownloaded(ui32 sceneId) const;

			//True while the scene is tracked by the client: streaming, waiting for its manifest or
			//finished and waiting to be consumed. The UI uses it to avoid duplicate requests.
			bool IsSceneActive(ui32 sceneId) const;

			//Moves a finished scene out of the client, the scene is no longer reported as downloaded.
			std::optional<DownloadedScene> ConsumeDownloadedScene(ui32 sceneId);

			ConnectionState GetConnectionState() const noexcept;
			bool IsConnected() const noexcept;
			std::string GetStatusMessage() const;

		private:
			bool ConnectSocket(std::string& errorMessage);
			void CloseSocket();
			void ShutdownSocket() noexcept;
			SOCKET SnapshotSocket() const;

			void ReceiveLoop();
			void HeartbeatLoop();
			void ReadPacket();
			void HandlePacket(const net::PacketHeader& header, const std::vector<char>& payload);
			void HandleManifest(const net::PacketHeader& header, const std::vector<char>& payload);
			void HandleChunk(const net::PacketHeader& header, const std::vector<char>& payload);
			void HandleSceneComplete(const net::PacketHeader& header);
			void HandleConnectionLost(const std::string& reason);

			bool TryReconnect();
			void RequestInflightScenes();
			bool SendPacket(net::MessageType type, ui32 sceneId, const void* payload = nullptr, ui32 payloadSize = 0);

			bool SleepInterruptible(std::chrono::milliseconds duration);
			void TouchLastReceive() noexcept;
			std::chrono::steady_clock::time_point GetLastReceiveTime() const noexcept;

			void SetState(ConnectionState state);
			void SetStatus(const std::string& message);
			std::shared_ptr<SceneDownloadBuffer> FindDownload(ui32 sceneId) const;

			net::WinsockGuard m_winsock{};

			mutable std::mutex m_socketMutex{};
			net::SocketHandle m_socket{};
			std::string m_host{};
			std::uint16_t m_port{ DefaultPort };

			std::thread m_receiveThread{};
			std::thread m_heartbeatThread{};
			std::atomic<bool> m_stopRequested{ false };
			mutable std::mutex m_wakeUpMutex{};
			std::condition_variable m_wakeUp{};

			std::atomic<ConnectionState> m_state{ ConnectionState::Disconnected };
			mutable std::mutex m_statusMutex{};
			std::string m_statusMessage{ "Not connected" };

			std::atomic<std::int64_t> m_lastReceiveMs{ 0 };
			std::atomic<ui32> m_reconnectAttempts{ 0 };

			mutable std::mutex m_scenesMutex{};
			std::map<ui32, std::shared_ptr<SceneDownloadBuffer>> m_downloads{};
			std::map<ui32, DownloadedScene> m_completedScenes{};
			std::map<ui32, std::uint32_t> m_sceneRestarts{};
	};
}
