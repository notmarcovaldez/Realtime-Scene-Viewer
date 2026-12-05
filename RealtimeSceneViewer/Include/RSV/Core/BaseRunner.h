#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Window/Window.h>
#include <RSV/Graphics/Renderer.h>
#include <RSV/Graphics/RenderObject.h>
#include <RSV/Graphics/Mesh.h>
#include <RSV/Graphics/Shader.h>
#include <RSV/Scene/Camera.h>
#include <RSV/UI/UIManager.h>
#include <chrono>
#include <memory>
#include <vector>

namespace rsv
{
	class BaseRunner
	{
		public:
			static constexpr i32 WindowWidth{ 1280 };
			static constexpr i32 WindowHeight{ 720 };

			//CONSTRUCTOR
			BaseRunner();

			//FUNCTIONS
			void Run();

		private:
			void CreateScene();
			void CreateUI();
			void Update(f32 deltaTime);
			void Render();

		private:
			//Window goes first so it is destroyed last, gl objects need the context alive
			Window m_window;
			Renderer m_renderer{};
			Camera m_camera;
			UIManager m_uiManager;
			std::unique_ptr<Shader> m_shader{};
			std::vector<std::unique_ptr<Mesh>> m_meshes{};
			std::vector<RenderObject> m_renderObjects{};
			std::chrono::steady_clock::time_point m_lastFrameTime{};
	};
}
