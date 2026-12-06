#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Network/NetworkClient.h>
#include <RSV/Network/NetworkTypes.h>
#include <RSV/UI/AUIElement.h>
#include <cstdint>
#include <functional>
#include <string>

namespace rsv
{
	//Ready to use "Scenes" panel for the network module.
	//It owns a NetworkClient, connects on demand, requests scene 0..sceneCount-1, draws a progress
	//bar per scene and lets the user cancel a stream. Finished scenes are handed to the optional
	//callback so the engine side can create meshes without this module knowing about Mesh/Renderer.
	//
	//Wiring it into the viewer is one call in BaseRunner::CreateUI() plus a scene-ready callback
	//that turns each DownloadedScene into meshes:
	//	auto panel = std::make_unique<SceneStreamPanel>(...);
	//	panel->SetSceneReadyCallback([this](DownloadedScene&& scene) { ... });
	//	m_uiManager.AddUIElement(std::move(panel));
	class SceneStreamPanel final : public AUIElement
	{
		public:
			using SceneReadyCallback = std::function<void(DownloadedScene&&)>;

			explicit SceneStreamPanel(std::string host = "127.0.0.1", std::uint16_t port = NetworkClient::DefaultPort, ui32 sceneCount = 5);
			~SceneStreamPanel() override;

			SceneStreamPanel(const SceneStreamPanel&) = delete;
			SceneStreamPanel& operator=(const SceneStreamPanel&) = delete;

			//Called on the render thread once per finished scene, safe place to upload meshes.
			void SetSceneReadyCallback(SceneReadyCallback callback);

			void Render() override;

			NetworkClient& GetClient() noexcept;
			const NetworkClient& GetClient() const noexcept;

		private:
			void RenderConnectionRow();
			void RenderSceneRow(ui32 sceneId);
			void PumpFinishedScenes();
			void ApplyHostInput();
			bool IsConnected() const noexcept;

			NetworkClient m_client{};
			std::string m_host{};
			std::uint16_t m_port{};
			int m_portInput{};
			ui32 m_sceneCount{};
			char m_hostBuffer[64]{};
			SceneReadyCallback m_onSceneReady{};
	};
}
