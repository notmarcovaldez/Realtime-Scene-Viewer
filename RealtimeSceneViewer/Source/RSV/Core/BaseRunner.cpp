#include <RSV/Core/BaseRunner.h>
#include <RSV/Math/MathUtility.h>
#include <RSV/Network/SceneStreamPanel.h>
#include <RSV/Resource/ObjLoader.h>
#include <exception>
#include <filesystem>
#include <iostream>

//UI Windows
#include <RSV/UI/UIFPSCounter.h>
#include <RSV/UI/UICameraControls.h>

using namespace rsv;

rsv::BaseRunner::BaseRunner() :
	m_window(WindowWidth, WindowHeight, "Realtime Scene Viewer"),
	m_camera({ 0.0f, 4.0f, 9.0f }, { 0.0f, 1.0f, 0.0f }, MathUtility::ToRadians(45.0f), m_window.GetAspectRatio()),
	m_uiManager(m_window),
	m_cameraController(m_camera, m_window, m_uiManager)
{
	m_renderer.Initialize();
	m_shader = std::make_unique<Shader>("Assets/Shaders/basic.vert", "Assets/Shaders/basic.frag");
	CreateScene();
	CreateUI();
	m_window.Show();
}

void rsv::BaseRunner::Run()
{
	m_lastFrameTime = std::chrono::steady_clock::now();

	while (!m_window.ShouldClose())
	{
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
		f32 deltaTime = std::chrono::duration<f32>(now - m_lastFrameTime).count();
		m_lastFrameTime = now;

		m_window.PollEvents();
		Update(deltaTime);
		Render();
		m_window.SwapBuffers();
	}
}

void rsv::BaseRunner::CreateScene()
{
	m_meshes.push_back(std::make_unique<Mesh>(Mesh::CreatePlaneData(24.0f)));
	m_meshes.back()->Upload();

	//The ground stays visible for every scene view, the streamed scenes provide the objects.
	RenderObject ground{};
	ground.mesh = m_meshes.back().get();
	ground.color = { 0.45f, 0.45f, 0.5f };
	m_renderObjects.push_back(ground);
}

void rsv::BaseRunner::CreateUI()
{
	auto scenePanel = std::make_unique<SceneStreamPanel>(m_textureLoader, "127.0.0.1", NetworkClient::DefaultPort, SceneSlotCount);

	scenePanel->SetSceneReadyCallback([this](DownloadedScene&& scene)
	{
		if (scene.sceneId >= SceneSlotCount)
		{
			return;
		}

		//A scene can be streamed again after an unload, never keep stale meshes around.
		ClearSceneSlot(scene.sceneId);

		SceneSlotRenderData& slot = m_sceneSlots[scene.sceneId];

		for (DownloadedModelInstance& model : scene.models)
		{
			const std::filesystem::path path = model.WriteObjToFile("Assets/Models/_streamed");
			if (path.empty())
			{
				std::cerr << "Could not write " << model.modelName << ".obj" << std::endl;
				continue;
			}

			std::unique_ptr<Mesh> mesh{};
			try
			{
				mesh = std::make_unique<Mesh>(ObjLoader::Load(path.string()));
			}
			catch (const std::exception& exception)
			{
				std::cerr << exception.what() << std::endl;
				continue;
			}
			
			//The temp .obj already served its purpose, keep the Assets folder clean.
			std::error_code error{};
			std::filesystem::remove(path, error);

			//Runs on the render thread right after ConsumeDownloadedScene(), so this is the only
			//place where OpenGL buffers for a streamed scene are created.
			mesh->Upload();

			RenderObject object{};
			object.mesh = mesh.get();
			object.color = { 0.80f, 0.82f, 0.88f };
			object.model = model.BuildModelMatrix();

			slot.renderObjects.push_back(object);
			slot.meshes.push_back(std::move(mesh));
		}
	});

	scenePanel->SetSceneUnloadedCallback([this](ui32 sceneId)
	{
		ClearSceneSlot(sceneId);
	});

	m_scenePanel = scenePanel.get();
	m_uiManager.AddUIElement(std::move(scenePanel));

	m_uiManager.AddUIElement(std::make_unique<UIFPSCounter>(
		1.5f,	//Font Scale
		25.0f,	//Padding
		false	//If on left side
	));

	m_uiManager.AddUIElement(std::make_unique<UICameraControls>());
}

void rsv::BaseRunner::ClearSceneSlot(ui32 sceneId)
{
	if (sceneId >= SceneSlotCount)
	{
		return;
	}

	SceneSlotRenderData& slot = m_sceneSlots[sceneId];
	slot.renderObjects.clear();
	slot.meshes.clear();
}

void rsv::BaseRunner::RenderSceneSlot(ui32 sceneId)
{
	if (sceneId >= SceneSlotCount)
	{
		return;
	}

	for (const RenderObject& object : m_sceneSlots[sceneId].renderObjects)
	{
		m_renderer.Draw(object, *m_shader, m_camera);
	}
}

void rsv::BaseRunner::Update(f32 deltaTime)
{
	m_cameraController.Update(deltaTime);
}

void rsv::BaseRunner::Render()
{
	m_camera.SetAspectRatio(m_window.GetAspectRatio());
	m_renderer.BeginFrame(m_window.GetWidth(), m_window.GetHeight());

	for (const RenderObject& object : m_renderObjects)
	{
		m_renderer.Draw(object, *m_shader, m_camera);
	}

	if (m_scenePanel != nullptr)
	{
		if (m_scenePanel->IsViewingAll())
		{
			//Only overlap the scenes once the whole set finished, the center bar covers the wait.
			if (m_scenePanel->IsViewAllReady())
			{
				for (ui32 sceneId = 0; sceneId < SceneSlotCount; sceneId++)
				{
					RenderSceneSlot(sceneId);
				}
			}
		}
		else
		{
			const int selected = m_scenePanel->GetSelectedScene();
			if (selected >= 0 && selected < static_cast<int>(SceneSlotCount) && m_scenePanel->IsSceneLoaded(static_cast<ui32>(selected)))
			{
				RenderSceneSlot(static_cast<ui32>(selected));
			}
		}
	}

	m_uiManager.NewFrame();
	m_uiManager.RenderUI();
}