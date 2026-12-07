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
			void CenterCursor(); //For centering the cam if the scene is being viewed

			//GETTERS
			i32 GetWidth() const noexcept;
			i32 GetHeight() const noexcept;
			f32 GetAspectRatio() const noexcept;
			void* GetHandle() const noexcept;
			void SetCursorVisible(bool visibility);
			bool IsCursorVisible() const noexcept;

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
			
			//Cursor visible on start but turns invisible if scene is pressed
			bool m_isCursorVisible{ true };
			i32 m_prevCursorX{ 0 };
			i32 m_prevCursorY{ 0 };
	};
}
