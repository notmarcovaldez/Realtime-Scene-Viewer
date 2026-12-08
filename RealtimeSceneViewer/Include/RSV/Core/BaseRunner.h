#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Window/Window.h>
#include <RSV/Graphics/Renderer.h>
#include <RSV/Graphics/RenderObject.h>
#include <RSV/Graphics/Mesh.h>
#include <RSV/Graphics/Shader.h>
#include <RSV/Scene/Camera.h>
#include <RSV/UI/UIManager.h>
#include <RSV/Controller/CameraController.h>
#include <array>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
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
			static constexpr ui32 MaxUploadsPerFrame{ 2 };

			//Owns the meshes streamed for one scene slot. Cleared when the slot is unloaded.
			struct SceneSlotRenderData
			{
				std::vector<std::unique_ptr<Mesh>> meshes{};
				std::vector<RenderObject> renderObjects{};
				ui32 generation{};
			};

			struct ParsedModel
			{
				ui32 sceneId{};
				ui32 generation{};
				MeshData data{};
				Matrix4x4 model{};
			};

			//Shared with the Threader tasks so they never point back into BaseRunner
			struct ParsedModelQueue
			{
				std::mutex mutex{};
				std::deque<ParsedModel> models{};
			};

			void CreateScene();
			void CreateUI();
			std::shared_ptr<rsv::Texture> CreateSceneThumbnail(ui32 sceneId, i32 width, i32 height);
			void UploadParsedModels();
			void Update(f32 deltaTime);
			void Render();
			//Camera is passed to rendering the scene slots since the preview camera is used to render the scene thumbnail
			void RenderSceneSlot(ui32 sceneId, const Camera& camera);
			void ClearSceneSlot(ui32 sceneId);

		private:
			//Window goes first so it is destroyed last, gl objects need the context alive
			Window m_window;
			Renderer m_renderer{};
			Camera m_camera;
			Camera m_scenePreviewCamera;

			//For creating the IMGUI panels
			UIManager m_uiManager;
			//For camera inputs
			CameraController m_cameraController;

			//Scene info
			std::unique_ptr<Shader> m_shader{};
			std::vector<std::unique_ptr<Mesh>> m_meshes{};
			std::vector<RenderObject> m_renderObjects{};
			std::array<SceneSlotRenderData, SceneSlotCount> m_sceneSlots{};
			std::shared_ptr<ParsedModelQueue> m_parsedModels{ std::make_shared<ParsedModelQueue>() };
			SceneStreamPanel* m_scenePanel{};
			UIViewportProgress* m_viewportProgress{};
			std::chrono::steady_clock::time_point m_lastFrameTime{};
	};
}
