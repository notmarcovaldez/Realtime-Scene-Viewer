#pragma once
#include "ClientSession.h"
#include "SceneGenerator.h"
#include <RSV/Network/SocketUtils.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace rsv::server
{
	//Timestamped console logging shared by every server component.
	void LogMessage(const std::string& message);
	std::string FormatBytes(std::uint64_t bytes);

	//Standalone TCP scene server.
	//Start() loads the models and pre-generates the scenes, Run() accepts clients until Stop().
	class SceneServer
	{
		public:
			static constexpr std::uint16_t DefaultPort{ 8080 };

			SceneServer();
			~SceneServer();

			SceneServer(const SceneServer&) = delete;
			SceneServer& operator=(const SceneServer&) = delete;
			SceneServer(SceneServer&&) = delete;
			SceneServer& operator=(SceneServer&&) = delete;

			//Empty modelsDirectory means "find Assets/Models automatically".
			bool Start(std::uint16_t port = DefaultPort, const std::filesystem::path& modelsDirectory = {});

			//Blocks in the accept loop until Stop() is called.
			void Run();

			//Safe to call from any thread, including the console control handler.
			void Stop() noexcept;

			//Stops accepting, terminates every session and closes the listener.
			void Shutdown();

			bool IsRunning() const noexcept
			{
				return m_running.load();
			}

			std::uint16_t GetPort() const noexcept
			{
				return m_port;
			}

			std::size_t GetSessionCount() const;

		private:
			void ReapSessions();

			net::WinsockGuard m_winsock{};
			net::SocketHandle m_listener{};
			SceneGenerator m_generator{};
			std::shared_ptr<const std::vector<SceneDefinition>> m_scenes{};
			std::uint16_t m_port{ DefaultPort };
			std::atomic<bool> m_running{ false };
			std::atomic<bool> m_stopRequested{ false };

			mutable std::mutex m_sessionsMutex{};
			std::vector<std::shared_ptr<ClientSession>> m_sessions{};
	};
}
