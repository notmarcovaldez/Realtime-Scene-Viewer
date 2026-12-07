#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <RSV/Controller/CameraController.h>
//For cam management
#include <RSV/Scene/Camera.h>
#include <RSV/Window/Window.h>
#include <RSV/UI/UIManager.h>
#include <RSV/Input/InputSystem.h>
//Windows and math for help with calcs
#include <RSV/Math/MathUtility.h>
#include <RSV/Math/Vec3.h>
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace rsv
{
	CameraController::CameraController(Camera& camera, Window& window, UIManager& uiManager) : 
		m_camera(camera),
		m_window(window),
		m_uiManager(uiManager)
	{
	}

	void CameraController::Update(f32 deltaTime)
	{
		//HOLD RIGHT CLICK to control the scene camera, won't move otherwise
		const bool lookButtonHeld = InputSystem::IsMouseButtonDown(MouseInput::MouseRight);

		// Only control the camera if the scene is not already controlled and the UI panels arent using the mouse either
		if (lookButtonHeld && !m_uiManager.WantsToCaptureMouse() && !m_isSceneControlled)
		{
			m_isSceneControlled = true;
			//Makes cursor invisible if the scene cam is being controlled
			m_window.SetCursorVisible(false);
		}

		//Stops the control if a UI panel is taking the cursor as input or if button is let go
		else if (!lookButtonHeld || (m_uiManager.WantsToCaptureMouse() && !m_isSceneControlled))
		{
			if (m_isSceneControlled)
			{
				m_isSceneControlled = false;
				//Make it visible again
				m_window.SetCursorVisible(true);
			}
		}

		//Cam control computations
		if (m_isSceneControlled)
		{
			//Rotation of camera
			m_yaw += InputSystem::GetMousePositionDelta().x * m_lookSensitivity;
			m_pitch -= InputSystem::GetMousePositionDelta().y * m_lookSensitivity;
			
			//Clamp the looking up and down of camera (so it doesnt flip)
			m_pitch = std::clamp(m_pitch, -89.0f, 89.0f);

			//Center the cursor every update so that the mouse can move freely
			m_window.CenterCursor();
		}

		//Zooming in and out of scene
		if (!m_uiManager.WantsToCaptureMouse())
		{
			//If using the scroll wheel, adjust the zoom of the camera (which is just moving it backwards/forwards)
			f32 scroll = InputSystem::GetScrollDelta();
			if (scroll != 0.0f)
			{
				m_forward = Vec3::Normalize(m_camera.GetTarget() - m_camera.GetPosition());
				m_camera.SetPosition(m_camera.GetPosition() + m_forward * (scroll * m_scrollSensitivity));
			}
		}

		//Recomputing vectors
		m_forward.x = std::cos(MathUtility::ToRadians(m_yaw)) * std::cos(MathUtility::ToRadians(m_pitch));
		m_forward.y = std::sin(MathUtility::ToRadians(m_pitch));
		m_forward.z = std::sin(MathUtility::ToRadians(m_yaw)) * std::cos(MathUtility::ToRadians(m_pitch));
		m_forward = Vec3::Normalize(m_forward);

		m_right = Vec3::Normalize(Vec3::Cross(m_forward, m_worldUp));

		//Keyboard Controls
		Vec3 position = m_camera.GetPosition();
		//Ensures that keyboard cannot be moved if input is being typed
		if (!m_uiManager.WantsToCaptureKeyboardInput())
		{
			f32 velocity = m_moveSpeed * deltaTime;

			//Basic WASD Controls
			if (InputSystem::IsKeyDown(KeyCode::W)) position += m_forward * velocity;
			if (InputSystem::IsKeyDown(KeyCode::S)) position -= m_forward * velocity;
			if (InputSystem::IsKeyDown(KeyCode::D)) position += m_right * velocity;
			if (InputSystem::IsKeyDown(KeyCode::A)) position -= m_right * velocity;
			if (InputSystem::IsKeyDown(KeyCode::Space)) position += m_worldUp * velocity;

			//Press Control and Space go up or down without needing to face up
			if (InputSystem::IsKeyDown(KeyCode::LeftControl) || 
				InputSystem::IsKeyDown(KeyCode::RightControl)) 
				position -= m_worldUp * velocity;
		}

		m_camera.SetPosition(position);
		m_camera.SetTarget(position + m_forward);
	}
}