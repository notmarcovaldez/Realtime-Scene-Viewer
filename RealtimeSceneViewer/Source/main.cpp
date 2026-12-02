#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <RSV/Core/BaseRunner.h>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main()
{
	try
	{
		wchar_t exePath[MAX_PATH];
		DWORD length = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
		if (length == 0 || length == MAX_PATH)
		{
			throw std::runtime_error("Could not find the exe folder, try moving the project to a shorter path");
		}
		std::filesystem::current_path(std::filesystem::path(exePath).parent_path());

		rsv::BaseRunner runner;
		runner.Run();
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		return 1;
	}

	return 0;
}
