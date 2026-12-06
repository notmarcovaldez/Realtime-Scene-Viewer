#include <RSV/Network/SocketUtils.h>
#include <climits>
#include <mutex>
#include <sstream>

namespace
{
	struct WinsockState
	{
		std::mutex mutex{};
		int referenceCount{};
		bool initialized{};
	};

	WinsockState& GetWinsockState()
	{
		static WinsockState state{};
		return state;
	}

	void CloseQuietly(SOCKET socket) noexcept
	{
		if (socket != INVALID_SOCKET)
		{
			closesocket(socket);
		}
	}
}

rsv::net::WinsockGuard::WinsockGuard() noexcept
{
	WinsockState& state = GetWinsockState();
	const std::lock_guard<std::mutex> lock{ state.mutex };

	if (state.referenceCount > 0)
	{
		state.referenceCount++;
		m_initialized = state.initialized;
		return;
	}

	WSADATA data{};
	const int result = WSAStartup(MAKEWORD(2, 2), &data);
	if (result != 0)
	{
		return;
	}

	state.initialized = true;
	state.referenceCount = 1;
	m_initialized = true;
}

rsv::net::WinsockGuard::~WinsockGuard()
{
	if (!m_initialized)
	{
		return;
	}

	WinsockState& state = GetWinsockState();
	const std::lock_guard<std::mutex> lock{ state.mutex };

	state.referenceCount--;
	if (state.referenceCount <= 0)
	{
		state.referenceCount = 0;
		state.initialized = false;
		WSACleanup();
	}
}

rsv::net::SocketHandle::SocketHandle(SOCKET socket) noexcept :
	m_socket(socket)
{
}

rsv::net::SocketHandle::~SocketHandle()
{
	Close();
}

rsv::net::SocketHandle::SocketHandle(SocketHandle&& other) noexcept :
	m_socket(other.m_socket)
{
	other.m_socket = INVALID_SOCKET;
}

rsv::net::SocketHandle& rsv::net::SocketHandle::operator=(SocketHandle&& other) noexcept
{
	if (this != &other)
	{
		Close();
		m_socket = other.m_socket;
		other.m_socket = INVALID_SOCKET;
	}

	return *this;
}

bool rsv::net::SocketHandle::Shutdown(int how) noexcept
{
	if (!IsValid())
	{
		return false;
	}

	return shutdown(m_socket, how) != SOCKET_ERROR;
}

void rsv::net::SocketHandle::Close() noexcept
{
	CloseQuietly(m_socket);
	m_socket = INVALID_SOCKET;
}

SOCKET rsv::net::SocketHandle::Release() noexcept
{
	const SOCKET socket = m_socket;
	m_socket = INVALID_SOCKET;
	return socket;
}

rsv::net::SocketHandle rsv::net::SocketUtils::CreateTcpSocket(int timeoutMs)
{
	const SOCKET socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (socket == INVALID_SOCKET)
	{
		return SocketHandle{};
	}

	if (!ApplyTimeouts(socket, timeoutMs))
	{
		CloseQuietly(socket);
		return SocketHandle{};
	}

	return SocketHandle{ socket };
}

bool rsv::net::SocketUtils::ApplyTimeouts(SOCKET socket, int timeoutMs)
{
	if (socket == INVALID_SOCKET)
	{
		return false;
	}

	const DWORD timeout = timeoutMs < 0 ? 0u : static_cast<DWORD>(timeoutMs);

	if (setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof timeout) == SOCKET_ERROR)
	{
		return false;
	}

	if (setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof timeout) == SOCKET_ERROR)
	{
		return false;
	}

	return true;
}

bool rsv::net::SocketUtils::SetNoDelay(SOCKET socket) noexcept
{
	if (socket == INVALID_SOCKET)
	{
		return false;
	}

	int enabled = 1;
	return setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enabled), sizeof enabled) != SOCKET_ERROR;
}

bool rsv::net::SocketUtils::SendAll(SOCKET socket, const void* data, std::size_t size)
{
	if (socket == INVALID_SOCKET)
	{
		return false;
	}

	const char* cursor = static_cast<const char*>(data);
	std::size_t sent = 0;

	while (sent < size)
	{
		const std::size_t remaining = size - sent;
		const int request = remaining > static_cast<std::size_t>(INT_MAX) ? INT_MAX : static_cast<int>(remaining);

		const int result = send(socket, cursor + sent, request, 0);
		if (result > 0)
		{
			sent += static_cast<std::size_t>(result);
			continue;
		}

		if (result == 0)
		{
			return false;
		}

		const int error = WSAGetLastError();
		if (error == WSAEINTR)
		{
			continue;
		}

		return false;
	}

	return true;
}

rsv::net::IoStatus rsv::net::SocketUtils::RecvAll(SOCKET socket, void* buffer, std::size_t size, int timeoutRetries)
{
	if (socket == INVALID_SOCKET)
	{
		return IoStatus::Closed;
	}

	if (size == 0)
	{
		return IoStatus::Ok;
	}

	char* cursor = static_cast<char*>(buffer);
	std::size_t received = 0;
	int retriesLeft = timeoutRetries < 0 ? 0 : timeoutRetries;

	while (received < size)
	{
		const std::size_t remaining = size - received;
		const int request = remaining > static_cast<std::size_t>(INT_MAX) ? INT_MAX : static_cast<int>(remaining);

		const int result = recv(socket, cursor + received, request, 0);
		if (result > 0)
		{
			received += static_cast<std::size_t>(result);
			continue;
		}

		if (result == 0)
		{
			return IoStatus::Closed;
		}

		const int error = WSAGetLastError();
		if (error == WSAEINTR)
		{
			continue;
		}

		if (error == WSAETIMEDOUT || error == WSAEWOULDBLOCK)
		{
			if (retriesLeft <= 0)
			{
				return IoStatus::Timeout;
			}

			retriesLeft--;
			continue;
		}

		return IoStatus::Error;
	}

	return IoStatus::Ok;
}

std::string rsv::net::SocketUtils::DescribeError(int errorCode)
{
	std::ostringstream stream;

	switch (errorCode)
	{
		case 0: return "no error";
		case WSAECONNREFUSED: return "connection refused (is SceneServer running?)";
		case WSAETIMEDOUT: return "socket timed out";
		case WSAECONNRESET: return "connection reset by the peer";
		case WSAECONNABORTED: return "connection aborted";
		case WSAENOTSOCK: return "invalid socket handle";
		case WSANOTINITIALISED: return "winsock was not initialized";
		case WSAEHOSTUNREACH: return "host unreachable";
		case WSAENETUNREACH: return "network unreachable";
		case WSAEADDRINUSE: return "address already in use";
		case WSAEADDRNOTAVAIL: return "address not available";
		case WSAEACCES: return "access denied by the firewall";
		default: break;
	}

	stream << "socket error " << errorCode;
	return stream.str();
}

std::string rsv::net::SocketUtils::GetLastErrorMessage()
{
	return DescribeError(WSAGetLastError());
}

std::string rsv::net::SocketUtils::DescribeEndpoint(const sockaddr_in& endpoint)
{
	std::ostringstream stream;

	const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&endpoint.sin_addr.s_addr);
	stream
		<< static_cast<int>(bytes[0]) << '.'
		<< static_cast<int>(bytes[1]) << '.'
		<< static_cast<int>(bytes[2]) << '.'
		<< static_cast<int>(bytes[3])
		<< ':' << ntohs(endpoint.sin_port);

	return stream.str();
}
