#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Network/NetworkClient.h>
#include <RSV/Network/NetworkTypes.h>
#include <RSV/UI/AUIElement.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>

//For thumbnails
#include <RSV/Math/Vec2.h>
#include <memory>

namespace rsv
{
	//"Scenes" panel and the viewport progress overlay.
	//It owns a NetworkClient and tracks one slot per scene (unloaded / loading / loaded). BaseRunner
	//calls RequestAllScenes() once at startup so all slots stream in the background; the same
	//request path is reused by Load, Load all and VIEW ALL, which also connect on demand.
	//The renderer polls GetSelectedScene()/IsViewingAll() every frame.
	//
	//The panel never touches meshes. PumpFinishedScenes() runs on the render thread and hands each
	//completed scene to the scene-ready callback right after ConsumeDownloadedScene(), which is the
	//only place where the engine side is allowed to create OpenGL buffers.
	class SceneStreamPanel final : public AUIElement
	{
		public:
			static constexpr ui32 MaxSceneCount{ 5 };
			static constexpr ui32 DefaultSceneCount{ 5 };

			using SceneReadyCallback = std::function<void(DownloadedScene&&)>;
			using SceneUnloadedCallback = std::function<void(ui32)>;

			explicit SceneStreamPanel(std::string host = "127.0.0.1", std::uint16_t port = NetworkClient::DefaultPort, ui32 sceneCount = DefaultSceneCount);
			~SceneStreamPanel() override;

			SceneStreamPanel(const SceneStreamPanel&) = delete;
			SceneStreamPanel& operator=(const SceneStreamPanel&) = delete;

			//Called on the render thread once per finished scene, safe place to upload meshes.
			void SetSceneReadyCallback(SceneReadyCallback callback);

			//Called on the render thread when a scene is unloaded, the engine side drops its meshes.
			void SetSceneUnloadedCallback(SceneUnloadedCallback callback);

			//Creating a thumbnail for the scene
			void SetSceneThumbnail(ui32 sceneId, std::shared_ptr<Texture> texture);
			Vec2 GetSceneThumbnailSize() const noexcept;
			f32 GetSceneThumbnailScale() const noexcept;

			void Render() override;

			NetworkClient& GetClient() noexcept;
			const NetworkClient& GetClient() const noexcept;

			//Requests every slot that is still unloaded, used to prefetch all scenes at startup.
			void RequestAllScenes();

			//Viewport state polled by the renderer.
			int GetSelectedScene() const noexcept;
			bool IsViewingAll() const noexcept;
			bool IsSceneLoaded(ui32 sceneId) const noexcept;
			bool IsSceneLoading(ui32 sceneId) const noexcept;
			ui32 GetLoadedSceneCount() const noexcept;
			f32 GetSceneProgress(ui32 sceneId) const noexcept;
			f32 GetOverallProgress() const noexcept;
			bool IsViewAllReady() const noexcept;

		private:
			enum class SlotStatus
			{
				Unloaded,
				Loading,
				Loaded
			};

			struct SceneSlot
			{
				SlotStatus status{ SlotStatus::Unloaded };
				f32 progress{ 0.0f };
				ui32 modelCount{ 0 };
				std::uint64_t totalBytes{ 0 };
				std::shared_ptr<Texture> sceneThumbnail{ nullptr };
			};

			void RenderConnectionRow();
			void RenderSceneRow(ui32 sceneId);
			void RenderScenePreview(ui32 sceneId);

			void RequestSlot(ui32 sceneId);
			void RequestMissingSlots();
			void UnloadSlot(ui32 sceneId);
			void SelectSlot(ui32 sceneId);

			void PumpFinishedScenes();
			void RefreshSlotProgress();
			void MaintainRequests();

			void ApplyHostInput();
			bool EnsureConnected();
			bool IsConnected() const noexcept;
			f32 GetSceneProgressRatio(ui32 sceneId) const noexcept;

			NetworkClient m_client{};
			std::string m_host{};
			std::uint16_t m_port{};
			int m_portInput{};
			ui32 m_sceneCount{};
			char m_hostBuffer[64]{};
			std::array<SceneSlot, MaxSceneCount> m_slots{};
			int m_selectedScene{ -1 }; //Set to -1 so the selected scene on run isnt anything (so no thumbnails highlighted)
			bool m_viewAll{ false };
			std::chrono::steady_clock::time_point m_lastRequestAttempt{};
			SceneReadyCallback m_onSceneReady{};
			SceneUnloadedCallback m_onSceneUnloaded{};
			std::shared_ptr<bool> m_isAlive{ std::make_shared<bool>(true) };

			Vec2 m_thumbnailSize{ 192.0f, 108.0f };
			f32 m_thumbnailScale{ 5.0f };
	};
}
