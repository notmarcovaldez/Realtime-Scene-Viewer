#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/Vec2.h>
#include <array>

namespace rsv
{
	//For keyboard keys
	enum class KeyCode
	{
		Unknown = 0,

		A, B, C, D, E, F,
		G, H, I, J, K, L,
		M, N, O, P, Q, R,
		S, T, U, V, W, X,
		Y, Z,

		Escape, Shift, Space,
		Enter, Backspace, Delete,
		LeftControl, RightControl,

		Count
	};
	//For mouse input
	enum class MouseInput : ui8
	{
		MouseLeft = 0,
		MouseRight,
		MouseMiddle,

		Count
	};

	class InputSystem
	{
	public:
		//FUNCTIONS
		static void BeginFrame() noexcept;

		//CHECKERS FOR KEYS and MOUSE INPUT
		static bool IsKeyDown(KeyCode key) noexcept;
		static bool IsMouseButtonDown(MouseInput input) noexcept;

		//Functions on what to do if state changed
		static void OnKeyStateChanged(KeyCode key, bool isDown) noexcept;
		static void OnMouseButtonChanged(MouseInput input, bool isDown) noexcept;
		static void OnMouseMoved(Vec2 movedToPos) noexcept;
		static void OnMouseScrolled(f32 delta) noexcept;
		static void ResetInputState() noexcept;

		//GETTERS & SETTERS
		static Vec2 GetMousePosition() noexcept;
		static Vec2 GetMousePositionDelta() noexcept;
		static f32 GetScrollDelta() noexcept;
		static void SetPreviousMousePosition(Vec2 pos) noexcept;

	private:
		//Array of size for the keys and the mousebuttons
		inline static std::array<bool, static_cast<size_t>(KeyCode::Count)> m_keys{};
		inline static std::array<bool, static_cast<size_t>(KeyCode::Count)> m_prevKeys{};
		inline static std::array<bool, static_cast<size_t>(MouseInput::Count)> m_mouseInputs{};

		//Mouse information
		inline static Vec2 m_currMousePosition{ 0.0f, 0.0f };
		inline static Vec2 m_prevMousePosition{ 0.0f, 0.0f };
		inline static Vec2 m_mousePositionDelta{ 0.0f, 0.0f };
		inline static f32 m_scrollDelta{ 0.0f };
		inline static bool m_isFirstMousePos{ true };
	};
}