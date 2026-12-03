#pragma once

#include <RSV/ImGui/imgui.h>
//#include <RSV/ImGui/imgui_impl_glfw.h>
#include <RSV/ImGui/imgui_impl_opengl3.h>
#include <RSV/Window/Window.h>

namespace rsv
{
	class UIManager
	{
		public:
			UIManager();

			void NewFrame();
			void Render();

		//private:
			//Window& m_window;
	};
}