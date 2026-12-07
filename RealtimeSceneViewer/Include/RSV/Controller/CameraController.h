#pragma once
#include <RSV/Core/Core.h>	
#include <RSV/Scene/Camera.h>
#include <RSV/UI/UIManager.h>
#include <RSV/Window/Window.h>

namespace rsv
{
	class CameraController
	{
		public:
			//CONSTRUCTOR
			explicit CameraController(Camera& camera, Window& window, UIManager& uiManager);

			//FUNCTIONS
			void Update(f32 deltaTime);

		private:
			//Reference to the camera its meant to control and the info of the window (for cursor visibility)
			Camera& m_camera;
			Window& m_window;
			UIManager& m_uiManager;

			Vec3 m_worldUp{ 0.0f, 1.0f, 0.0f };
			Vec3 m_right{ 1.0f, 0.0f, 0.0f };
			Vec3 m_forward{ 0.0f, 0.0f, -1.0f };

			//Cam Yaw and pitch in degrees
			f32 m_yaw{ -90.0f };   
			f32 m_pitch{ -20.0f }; 

			//Movement and sensitivity default vals
			f32 m_moveSpeed{ 10.0f };
			f32 m_lookSensitivity{ 0.2f };
			f32 m_scrollSensitivity{ 1.25f };
			bool m_isSceneControlled{ false };
	};
}