#include <RSV/Core/BaseRunner.h>
#include <RSV/Math/MathUtility.h>
#include <RSV/Network/SceneStreamPanel.h>
#include <RSV/Resource/ObjLoader.h>
#include <exception>
#include <filesystem>
#include <iostream>

//UI Windows
#include <RSV/UI/Panels/UIFPSCounter.h>

using namespace rsv;

rsv::BaseRunner::BaseRunner() :
	m_window(WindowWidth, WindowHeight, "Realtime Scene Viewer"),
	m_camera({ 0.0f, 4.0f, 9.0f }, { 0.0f, 1.0f, 0.0f }, MathUtility::ToRadians(45.0f), m_window.GetAspectRatio()),
	m_uiManager(m_window)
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
	m_meshes.push_back(std::make_unique<Mesh>(Mesh::CreatePlaneData(12.0f)));
	m_meshes.back()->Upload();

	RenderObject ground{};
	ground.mesh = m_meshes.back().get();
	ground.color = { 0.45f, 0.45f, 0.5f };
	m_renderObjects.push_back(ground);

	struct ModelPlacement
	{
		std::string name;
		Matrix4x4 orientation;
		Vec3 position;
		f32 rotation;
		f32 height;
		Vec3 color;
	};

	const ModelPlacement placements[] =
	{
		{ "lucy", Matrix4x4::RotationX(MathUtility::ToRadians(-90.0f)), { -3.0f, 0.0f, 0.0f }, 180.0f, 2.6f, { 0.85f, 0.82f, 0.75f } },
		{ "stanford-bunny", Matrix4x4::Identity(), { 0.0f, 0.0f, 0.5f }, 0.0f, 1.2f, { 0.5f, 0.8f, 0.45f } },
		{ "teapot", Matrix4x4::Identity(), { 3.0f, 0.0f, 0.5f }, 30.0f, 0.9f, { 0.9f, 0.75f, 0.35f } },
		{ "cat", Matrix4x4::Identity(), { 1.5f, 0.0f, 3.0f }, -60.0f, 1.3f, { 0.95f, 0.6f, 0.3f } },
		{ "dog", Matrix4x4::Identity(), { -1.5f, 0.0f, 2.8f }, 60.0f, 1.1f, { 0.6f, 0.45f, 0.35f } }
	};

	for (const ModelPlacement& placement : placements)
	{
		std::cout << "Loading " << placement.name << std::endl;

		m_meshes.push_back(std::make_unique<Mesh>(ObjLoader::Load("Assets/Models/" + placement.name + ".obj", placement.orientation)));
		m_meshes.back()->Upload();

		RenderObject object{};
		object.mesh = m_meshes.back().get();
		object.color = placement.color;
		object.model = Matrix4x4::Translate(placement.position) * Matrix4x4::RotationY(MathUtility::ToRadians(placement.rotation)) * Matrix4x4::Scale(Vec3{ placement.height });
		m_renderObjects.push_back(object);
	}
}

void rsv::BaseRunner::CreateUI()
{
	auto scenePanel = std::make_unique<SceneStreamPanel>("127.0.0.1", NetworkClient::DefaultPort, 5);
	scenePanel->SetSceneReadyCallback([this](DownloadedScene&& scene)
	{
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

			mesh->Upload();
			m_meshes.push_back(std::move(mesh));

			RenderObject object{};
			object.mesh = m_meshes.back().get();
			object.color = { 0.80f, 0.82f, 0.88f };
			object.model = model.BuildModelMatrix();
			m_renderObjects.push_back(object);
		}
	});

	m_uiManager.AddUIElement(std::move(scenePanel));
	
	m_uiManager.AddUIElement(std::make_unique<UIFPSCounter>(
		1.5f,	//Font Scale
		25.0f,	//Padding
		false	//If on left side
	));
}

void rsv::BaseRunner::Update(f32 deltaTime)
{
}

void rsv::BaseRunner::Render()
{
	m_camera.SetAspectRatio(m_window.GetAspectRatio());
	m_renderer.BeginFrame(m_window.GetWidth(), m_window.GetHeight());

	for (const RenderObject& object : m_renderObjects)
	{
		m_renderer.Draw(object, *m_shader, m_camera);
	}
	
	m_uiManager.NewFrame();
	m_uiManager.RenderUI();
}