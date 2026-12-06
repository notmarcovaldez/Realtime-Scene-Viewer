#include "SceneServer.h"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

namespace
{
	std::mutex& GetLogMutex()
	{
		static std::mutex mutex{};
		return mutex;
	}

	std::string GetThreadTag()
	{
		std::ostringstream stream;
		stream << std::this_thread::get_id();
		return stream.str();
	}
}

void rsv::server::LogMessage(const std::string& message)
{
	const std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
	const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
	const std::chrono::milliseconds milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

	std::tm localTime{};
#ifdef _MSC_VER
	localtime_s(&localTime, &seconds);
#else
	localTime = *std::localtime(&seconds);
#endif

	std::ostringstream stream;
	stream
		<< '[' << std::put_time(&localTime, "%H:%M:%S")
		<< '.' << std::setfill('0') << std::setw(3) << milliseconds.count()
		<< "][" << GetThreadTag() << "] "
		<< message;

	const std::lock_guard<std::mutex> lock{ GetLogMutex() };
	std::cout << stream.str() << std::endl;
}

std::string rsv::server::FormatBytes(std::uint64_t bytes)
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

rsv::server::SceneServer::SceneServer() = default;

rsv::server::SceneServer::~SceneServer()
{
	Shutdown();
}

bool rsv::server::SceneServer::Start(std::uint16_t port, const std::filesystem::path& modelsDirectory)
{
	if (!m_winsock.IsInitialized())
	{
		LogMessage("Could not initialize Winsock");
		return false;
	}

	m_port = port;

	const std::filesystem::path resolvedDirectory = modelsDirectory.empty() ? SceneGenerator::ResolveModelsDirectory() : modelsDirectory;

	if (!m_generator.LoadAssets(resolvedDirectory))
	{
		LogMessage("Model loading failed, pass --assets <folder> to point at Assets/Models");
		return false;
	}

	m_generator.GenerateScenes(SceneGenerator::DefaultSceneCount);

	auto scenes = std::make_shared<std::vector<SceneDefinition>>(m_generator.GetScenes());
	m_scenes = scenes;

	m_listener = net::SocketUtils::CreateTcpSocket();
	if (!m_listener.IsValid())
	{
		LogMessage("Could not create the listener socket: " + net::SocketUtils::GetLastErrorMessage());
		return false;
	}

	int reuseAddress = 1;
	if (setsockopt(m_listener.Get(), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuseAddress), static_cast<int>(sizeof reuseAddress)) == SOCKET_ERROR)
	{
		LogMessage("Could not set SO_REUSEADDR: " + net::SocketUtils::GetLastErrorMessage());
	}

	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_ANY);
	address.sin_port = htons(m_port);

	if (bind(m_listener.Get(), reinterpret_cast<const sockaddr*>(&address), static_cast<int>(sizeof address)) == SOCKET_ERROR)
	{
		LogMessage("Could not bind port " + std::to_string(m_port) + ": " + net::SocketUtils::GetLastErrorMessage());
		return false;
	}

	if (listen(m_listener.Get(), SOMAXCONN) == SOCKET_ERROR)
	{
		LogMessage("Could not listen on port " + std::to_string(m_port) + ": " + net::SocketUtils::GetLastErrorMessage());
		return false;
	}

	m_stopRequested.store(false);

	//Mark running before Run() is called. It is set again inside Run(), but a caller that polls
	//IsRunning() right after Start() would otherwise see false and shut the server down instantly.
	m_running.store(true);

	LogMessage("SceneServer listening on port " + std::to_string(m_port) + " with " + std::to_string(m_scenes->size()) + " scene(s) ready");
	return true;
}

void rsv::server::SceneServer::Run()
{
	if (!m_listener.IsValid())
	{
		LogMessage("Run() called before a successful Start()");
		return;
	}

	m_running.store(true);
	LogMessage("Waiting for clients");

	while (!m_stopRequested.load())
	{
		fd_set readSet{};
		FD_ZERO(&readSet);
		FD_SET(m_listener.Get(), &readSet);

		//Poll instead of blocking in accept so Stop() is noticed within half a second.
		timeval timeout{};
		timeout.tv_sec = 0;
		timeout.tv_usec = 500 * 1000;

		const int ready = select(0, &readSet, nullptr, nullptr, &timeout);
		if (ready == SOCKET_ERROR)
		{
			if (!m_stopRequested.load())
			{
				LogMessage("select() failed: " + net::SocketUtils::GetLastErrorMessage());
			}
			break;
		}

		ReapSessions();

		if (ready == 0)
		{
			continue;
		}

		sockaddr_in endpoint{};
		int endpointLength = static_cast<int>(sizeof endpoint);

		const SOCKET clientSocket = accept(m_listener.Get(), reinterpret_cast<sockaddr*>(&endpoint), &endpointLength);
		if (clientSocket == INVALID_SOCKET)
		{
			if (!m_stopRequested.load())
			{
				LogMessage("accept() failed: " + net::SocketUtils::GetLastErrorMessage());
			}
			continue;
		}

		auto session = std::make_shared<ClientSession>(net::SocketHandle{ clientSocket }, endpoint, m_scenes);
		LogMessage(session->GetLabel() + " connected");

		session->Start();
		{
			const std::lock_guard<std::mutex> lock{ m_sessionsMutex };
			m_sessions.push_back(session);
		}
	}

	m_running.store(false);
	LogMessage("Accept loop finished");
}

void rsv::server::SceneServer::Stop() noexcept
{
	m_stopRequested.store(true);
}

void rsv::server::SceneServer::Shutdown()
{
	m_stopRequested.store(true);

	if (!m_listener.IsValid())
	{
		m_running.store(false);
		return;
	}

	std::vector<std::shared_ptr<ClientSession>> sessions{};
	{
		const std::lock_guard<std::mutex> lock{ m_sessionsMutex };
		sessions.swap(m_sessions);
	}

	for (const std::shared_ptr<ClientSession>& session : sessions)
	{
		session->RequestStop();
	}

	for (const std::shared_ptr<ClientSession>& session : sessions)
	{
		session->Join();
	}

	m_listener.Close();
	m_running.store(false);

	LogMessage("SceneServer stopped");
}

std::size_t rsv::server::SceneServer::GetSessionCount() const
{
	const std::lock_guard<std::mutex> lock{ m_sessionsMutex };
	return m_sessions.size();
}

void rsv::server::SceneServer::ReapSessions()
{
	std::vector<std::shared_ptr<ClientSession>> finished{};
	{
		const std::lock_guard<std::mutex> lock{ m_sessionsMutex };
		for (const std::shared_ptr<ClientSession>& session : m_sessions)
		{
			if (session->IsFinished())
			{
				finished.push_back(session);
			}
		}
	}

	if (finished.empty())
	{
		return;
	}

	for (const std::shared_ptr<ClientSession>& session : finished)
	{
		session->Join();
	}

	{
		const std::lock_guard<std::mutex> lock{ m_sessionsMutex };
		m_sessions.erase(
			std::remove_if(m_sessions.begin(), m_sessions.end(), [](const std::shared_ptr<ClientSession>& session)
			{
				return session->IsFinished();
			}),
			m_sessions.end());
	}
}
