#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "SceneServer.h"
#include <windows.h>
#include <atomic>
#include <chrono>
#include <conio.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
	std::atomic<bool>* g_stopSignal = nullptr;

	BOOL WINAPI HandleConsoleSignal(DWORD signal)
	{
		if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT || signal == CTRL_CLOSE_EVENT)
		{
			if (g_stopSignal != nullptr)
			{
				g_stopSignal->store(true);
			}

			return TRUE;
		}

		return FALSE;
	}

	void PrintUsage(const char* executable)
	{
		std::cout
			<< "Usage: " << executable << " [--port <port>] [--assets <models folder>]\n"
			<< "  --port, -p    TCP port to listen on, defaults to 8080\n"
			<< "  --assets, -a  Folder with cat.obj, dog.obj, teapot.obj, stanford-bunny.obj and lucy.obj\n"
			<< "  --help, -h    Show this text\n";
	}

	//Keeps the console window open when the server cannot start, so the log can be read instead
	//of the window flashing closed. Returns immediately when stdin is redirected.
	void WaitForEnter()
	{
		std::cout << "\nPress Enter to close this window..." << std::flush;
		std::cin.clear();
		std::cin.get();
	}
}

int main(int argc, char* argv[])
{
	std::uint16_t port = rsv::server::SceneServer::DefaultPort;
	std::filesystem::path assetsDirectory{};

	try
	{
		for (int index = 1; index < argc; index++)
		{
			const std::string argument{ argv[index] };

			if (argument == "--help" || argument == "-h")
			{
				PrintUsage(argv[0]);
				return 0;
			}

			if ((argument == "--port" || argument == "-p") && index + 1 < argc)
			{
				port = static_cast<std::uint16_t>(std::stoi(argv[++index]));
				continue;
			}

			if ((argument == "--assets" || argument == "-a") && index + 1 < argc)
			{
				assetsDirectory = std::filesystem::path{ argv[++index] };
				continue;
			}

			std::cerr << "Unknown argument: " << argument << '\n';
			PrintUsage(argv[0]);
			return 1;
		}
	}
	catch (const std::exception& exception)
	{
		std::cerr << "Invalid arguments: " << exception.what() << '\n';
		PrintUsage(argv[0]);
		return 1;
	}

	std::cout << "=== Realtime Scene Viewer Server ===" << std::endl;

	rsv::server::SceneServer server{};
	if (!server.Start(port, assetsDirectory))
	{
		std::cerr << "SceneServer could not start, see the log above" << std::endl;
		WaitForEnter();
		return 1;
	}

	std::atomic<bool> stopRequested{ false };
	g_stopSignal = &stopRequested;
	SetConsoleCtrlHandler(HandleConsoleSignal, TRUE);

	std::thread serverThread{ [&server] { server.Run(); } };

	std::cout << "\nPress Enter (or Ctrl+C) to stop the server.\n" << std::flush;

	bool userRequestedStop = false;

	while (!stopRequested.load() && server.IsRunning())
	{
		if (_kbhit() != 0)
		{
			const int key = _getch();
			if (key == '\r' || key == '\n')
			{
				userRequestedStop = true;
				break;
			}

			continue;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds{ 100 });
	}

	if (stopRequested.load())
	{
		userRequestedStop = true;
	}

	server.Stop();
	if (serverThread.joinable())
	{
		serverThread.join();
	}

	server.Shutdown();
	g_stopSignal = nullptr;

	//The accept loop died on its own (for example select() failed) - keep the log on screen.
	if (!userRequestedStop)
	{
		WaitForEnter();
	}

	return 0;
}
