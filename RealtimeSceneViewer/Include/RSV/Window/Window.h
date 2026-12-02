#pragma once
#include <RSV/Core/Core.h>
#include <string>

namespace rsv
{
	class Window
	{
		rsv_disable_copy_and_move(Window)

		public:
			//CONSTRUCTOR
			Window(i32 width, i32 height, const std::string& title);

			//FUNCTIONS
			void Show();
			bool ShouldClose() const noexcept;
			void PollEvents();
			void SwapBuffers();

			//GETTERS
			i32 GetWidth() const noexcept;
			i32 GetHeight() const noexcept;
			f32 GetAspectRatio() const noexcept;
			void* GetHandle() const noexcept;

			//DESTRUCTOR
			~Window();

		private:
			void UpdateSize();
			void Destroy();

		private:
			void* m_handle{};
			void* m_deviceContext{};
			void* m_renderContext{};
			i32 m_width{};
			i32 m_height{};
			f32 m_aspectRatio{ 1.0f };
			bool m_shouldClose{};
	};
}
