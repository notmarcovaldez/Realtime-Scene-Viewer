#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstddef>
#include <cstdint>
#include <string>

#pragma comment(lib, "Ws2_32.lib")

//Thin, dependency free Winsock2 layer shared by the client module and SceneServer.
//Nothing in here may include an RSV/ engine header so the standalone console server can compile it too.
namespace rsv::net
{
	inline constexpr int DefaultSocketTimeoutMs{ 3000 };

	enum class IoStatus
	{
		Ok,
		Timeout,
		Closed,
		Error
	};

	//RAII WSAStartup/WSACleanup with a refcount so multiple owners in one process are safe.
	class WinsockGuard
	{
		public:
			WinsockGuard() noexcept;
			~WinsockGuard();

			WinsockGuard(const WinsockGuard&) = delete;
			WinsockGuard& operator=(const WinsockGuard&) = delete;
			WinsockGuard(WinsockGuard&&) = delete;
			WinsockGuard& operator=(WinsockGuard&&) = delete;

			bool IsInitialized() const noexcept
			{
				return m_initialized;
			}

		private:
			bool m_initialized{};
	};

	//RAII owner of one SOCKET, closing is idempotent so the handle never leaks.
	class SocketHandle
	{
		public:
			SocketHandle() noexcept = default;
			explicit SocketHandle(SOCKET socket) noexcept;
			~SocketHandle();

			SocketHandle(const SocketHandle&) = delete;
			SocketHandle& operator=(const SocketHandle&) = delete;
			SocketHandle(SocketHandle&& other) noexcept;
			SocketHandle& operator=(SocketHandle&& other) noexcept;

			SOCKET Get() const noexcept
			{
				return m_socket;
			}

			bool IsValid() const noexcept
			{
				return m_socket != INVALID_SOCKET;
			}

			bool Shutdown(int how = SD_BOTH) noexcept;
			void Close() noexcept;
			SOCKET Release() noexcept;

		private:
			SOCKET m_socket{ INVALID_SOCKET };
	};

	class SocketUtils
	{
		public:
			//Creates a TCP socket with SO_RCVTIMEO/SO_SNDTIMEO already applied.
			static SocketHandle CreateTcpSocket(int timeoutMs = DefaultSocketTimeoutMs);
			static bool ApplyTimeouts(SOCKET socket, int timeoutMs = DefaultSocketTimeoutMs);
			static bool SetNoDelay(SOCKET socket) noexcept;

			//Writes every byte or fails, a socket timeout counts as a failure.
			static bool SendAll(SOCKET socket, const void* data, std::size_t size);

			//Reads exactly size bytes. A receive timeout is retried timeoutRetries times before
			//IoStatus::Timeout is reported, so a partially received frame is not thrown away.
			static IoStatus RecvAll(SOCKET socket, void* buffer, std::size_t size, int timeoutRetries = 3);

			static std::string DescribeError(int errorCode);
			static std::string GetLastErrorMessage();
			static std::string DescribeEndpoint(const sockaddr_in& endpoint);
	};
}
