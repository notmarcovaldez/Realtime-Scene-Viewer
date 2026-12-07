#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Window/Window.h>
#include <RSV/Graphics/Renderer.h>
#include <RSV/Graphics/RenderObject.h>
#include <RSV/Graphics/Mesh.h>
#include <RSV/Graphics/Shader.h>
#include <RSV/Scene/Camera.h>
#include <RSV/UI/UIManager.h>
#include <RSV/Resource/TextureLoader.h>
#include <RSV/Controller/CameraController.h>
#include <array>
#include <chrono>
#include <memory>
#include <vector>

namespace rsv
{
	class SceneStreamPanel;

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
			static constexpr ui32 SceneSlotCount{ 5 };

			//Owns the meshes streamed for one scene slot. Cleared when the slot is unloaded.
			struct SceneSlotRenderData
			{
				std::vector<std::unique_ptr<Mesh>> meshes{};
				std::vector<RenderObject> renderObjects{};
			};

			void CreateScene();
			void CreateUI();
			void Update(f32 deltaTime);
			void Render();
			void RenderSceneSlot(ui32 sceneId);
			void ClearSceneSlot(ui32 sceneId);

		private:
			//Window goes first so it is destroyed last, gl objects need the context alive
			Window m_window;
			Renderer m_renderer{};
			Camera m_camera;

			//For creating the IMGUI panels
			UIManager m_uiManager;
			//For creating the thumbnails on the scenes
			TextureLoader m_textureLoader;
			//For camera inputs
			CameraController m_cameraController;

			//Scene info
			std::unique_ptr<Shader> m_shader{};
			std::vector<std::unique_ptr<Mesh>> m_meshes{};
			std::vector<RenderObject> m_renderObjects{};
			std::array<SceneSlotRenderData, SceneSlotCount> m_sceneSlots{};
			SceneStreamPanel* m_scenePanel{};
			std::chrono::steady_clock::time_point m_lastFrameTime{};
	};
}
