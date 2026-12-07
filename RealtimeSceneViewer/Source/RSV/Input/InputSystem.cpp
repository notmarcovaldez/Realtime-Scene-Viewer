#include <RSV/Input/InputSystem.h>

namespace rsv
{
	void InputSystem::BeginFrame() noexcept
	{
		m_mousePositionDelta = 0.0f;
		m_scrollDelta = 0.0f;
	}

	bool InputSystem::IsKeyDown(KeyCode key) noexcept
	{
		const size_t index = static_cast<size_t>(key);
		if (key == KeyCode::Unknown || index >= m_keys.size())
		{
			return false;
		}
		return m_keys[index];
	}

	bool InputSystem::IsMouseButtonDown(MouseInput input) noexcept
	{
		return m_mouseInputs[static_cast<size_t>(input)];
	}

	void InputSystem::OnKeyStateChanged(KeyCode key, bool isDown) noexcept
	{
		const size_t index = static_cast<size_t>(key);
		if (key != KeyCode::Unknown && index < m_keys.size())
		{
			m_keys[index] = isDown;
		}
	}

	void InputSystem::OnMouseButtonChanged(MouseInput input, bool isDown) noexcept
	{
		m_mouseInputs[static_cast<size_t>(input)] = isDown;
	}

	void InputSystem::OnMouseMoved(Vec2 movedToPos) noexcept
	{
		if (m_isFirstMousePos)
		{
			m_isFirstMousePos = false;
		}

		m_mousePositionDelta += (movedToPos - m_prevMousePosition);
		m_prevMousePosition = movedToPos;
		m_currMousePosition = movedToPos;
	}

	void InputSystem::OnMouseScrolled(f32 delta) noexcept
	{
		m_scrollDelta += delta;
	}

	void InputSystem::ResetInputState() noexcept
	{
		m_keys.fill(false);
		m_mouseInputs.fill(false);
		m_isFirstMousePos = true;
	}

	Vec2 InputSystem::GetMousePosition() noexcept
	{
		return m_currMousePosition;
	}

	Vec2 InputSystem::GetMousePositionDelta() noexcept
	{
		return m_mousePositionDelta;
	}

	f32 InputSystem::GetScrollDelta() noexcept
	{
		return m_scrollDelta;
	}

	void InputSystem::SetPreviousMousePosition(Vec2 pos) noexcept
	{
		m_prevMousePosition = pos;
		m_currMousePosition = pos;
		m_isFirstMousePos = false;
	}

}