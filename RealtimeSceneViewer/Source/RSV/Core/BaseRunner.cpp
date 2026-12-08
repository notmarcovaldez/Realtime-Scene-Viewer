#include <RSV/Core/BaseRunner.h>
#include <RSV/Math/MathUtility.h>
#include <RSV/Network/SceneStreamPanel.h>
#include <RSV/Resource/ObjLoader.h>
#include <RSV/Threading/Threader.h>
#include <RSV/Resource/Texture.h>
#include <exception>
#include <filesystem>
#include <iostream>

//UI Windows
#include <RSV/UI/UIFPSCounter.h>
#include <RSV/UI/UIThreadProgress.h>
#include <RSV/UI/UIViewportProgress.h>
#include <glad/glad.h>

using namespace rsv;

rsv::BaseRunner::BaseRunner() :
	m_window(WindowWidth, WindowHeight, "Realtime Scene Viewer"),
	m_camera({ 0.0f, 6.0f, 20.0f }, { 0.0f, 1.0f, 0.0f }, MathUtility::ToRadians(45.0f), m_window.GetAspectRatio()),
	m_scenePreviewCamera({ 0.0f, 6.0f, 20.0f }, { 0.0f, 1.0f, 0.0f }, MathUtility::ToRadians(45.0f), m_window.GetAspectRatio()),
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
	ground.model = Matrix4x4::Translate({ 0.0f, -5.0f, 0.0f });
	ground.color = { 0.45f, 0.45f, 0.5f };
	m_renderObjects.push_back(ground);
}

void rsv::BaseRunner::CreateUI()
{
	auto scenePanel = std::make_unique<SceneStreamPanel>("127.0.0.1", NetworkClient::DefaultPort, SceneSlotCount);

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
			Threader::getInstance().addTask([queue = m_parsedModels, sceneId = scene.sceneId, generation = slot.generation, matrix = model.BuildModelMatrix(), name = model.modelName, objData = std::move(model.objData)]()
			{
				ParsedModel parsed{};
				parsed.sceneId = sceneId;
				parsed.generation = generation;
				parsed.data = ObjLoader::LoadFromMemory(std::string(objData.begin(), objData.end()), name);
				parsed.model = matrix;

				std::lock_guard<std::mutex> lock{ queue->mutex };
				queue->models.push_back(std::move(parsed));
			});
		}
	});

	scenePanel->SetSceneUnloadedCallback([this](ui32 sceneId)
	{
		ClearSceneSlot(sceneId);
	});

	m_scenePanel = scenePanel.get();

	//Prefetch all 5 scenes at startup through the regular Load / VIEW ALL request path.
	m_scenePanel->RequestAllScenes();

	m_uiManager.AddUIElement(std::move(scenePanel));

	m_uiManager.AddUIElement(std::make_unique<UIFPSCounter>(
		1.5f,	//Font Scale
		25.0f,	//Padding
		false	//If on left side
	));

	m_uiManager.AddUIElement(std::make_unique<UIThreadProgress>());

	//Added last so the centered loading bar stays on top of every other panel.
	auto viewportProgress = std::make_unique<UIViewportProgress>();
	m_viewportProgress = viewportProgress.get();
	m_uiManager.AddUIElement(std::move(viewportProgress));
}

std::shared_ptr<rsv::Texture> rsv::BaseRunner::CreateSceneThumbnail(ui32 sceneId, i32 width, i32 height)
{
	//Create the render target (an image that we will draw onto)
	auto thumbnail = Texture::CreateRenderTarget(width, height);

	//Copy the current set of viewports and clear colors to restore later
	GLint prevViewport[4]{};
	GLfloat prevClearColor[4]{};
	glGetIntegerv(GL_VIEWPORT, prevViewport);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClearColor);

	m_renderer.BeginFrame(width, height);

	//Create frame buffers and depth buffers to draw onto the render target
	GLuint FBO = 0;
	GLuint depthRBO = 0;
	glGenFramebuffers(1, &FBO);
	glBindFramebuffer(GL_FRAMEBUFFER, FBO);

	//Attach the framebuffer onto the thumbnail
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, thumbnail->GetID(), 0);
	
	glGenRenderbuffers(1, &depthRBO);
	glBindRenderbuffer(GL_RENDERBUFFER, depthRBO);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRBO);

	//Verify that frame buffer was successfully created
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
	{
		//Set viewport based on the scene panel image dimensions
		glViewport(0, 0, width, height);
		glEnable(GL_DEPTH_TEST);
		glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		//Draw the scene but onto the frame buffer instead
		for (const RenderObject& groundObject : m_renderObjects)
		{
			m_renderer.Draw(groundObject, *m_shader, m_scenePreviewCamera);
		}

		RenderSceneSlot(sceneId, m_scenePreviewCamera);
	}

	//Restore main FBO and RBO and clean up the bindings
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	glBindTexture(GL_TEXTURE_2D, thumbnail->GetID());
	glGenerateMipmap(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);

	glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
	glClearColor(prevClearColor[0], prevClearColor[1], prevClearColor[2], prevClearColor[3]);

	glDeleteRenderbuffers(1, &depthRBO);
	glDeleteFramebuffers(1, &FBO);

	//Return the created image, which will be used to place onto the scene thumbnail
	return thumbnail;
}

void rsv::BaseRunner::UploadParsedModels()
{
	for (ui32 i = 0; i < MaxUploadsPerFrame; i++)
	{
		ParsedModel parsed{};
		{
			std::lock_guard<std::mutex> lock{ m_parsedModels->mutex };
			if (m_parsedModels->models.empty())
			{
				return;
			}

			parsed = std::move(m_parsedModels->models.front());
			m_parsedModels->models.pop_front();
		}

		SceneSlotRenderData& slot = m_sceneSlots[parsed.sceneId];

		//The slot was unloaded or streamed again while this model was parsing
		if (parsed.generation != slot.generation)
		{
			continue;
		}

		std::unique_ptr<Mesh> mesh = std::make_unique<Mesh>(std::move(parsed.data));
		mesh->Upload();

		RenderObject object{};
		object.mesh = mesh.get();
		object.color = { 0.80f, 0.82f, 0.88f };
		object.model = parsed.model;

		slot.renderObjects.push_back(object);
		slot.meshes.push_back(std::move(mesh));

		//Create the scene thumbnails and place it on the scene panel once the models have loaded
		if (m_scenePanel != nullptr)
		{
			//Clamping so rescaling doesnt go beyond resolution
			const f32 thumbnailScale = m_scenePanel->GetSceneThumbnailScale();
			const Vec2 thumbnailSize = m_scenePanel->GetSceneThumbnailSize();
			const f32 thumbnailWidth = std::clamp(static_cast<f32>(thumbnailSize.x) * thumbnailScale, 192.0f, 1280.0f);
			const f32 thumbnailHeight = std::clamp(static_cast<f32>(thumbnailSize.y) * thumbnailScale, 108.0f, 720.0f);

			auto thumbnail = CreateSceneThumbnail(parsed.sceneId, thumbnailWidth, thumbnailHeight);
			m_scenePanel->SetSceneThumbnail(parsed.sceneId, std::move(thumbnail));
		}
	}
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
	slot.generation++;
}

void rsv::BaseRunner::RenderSceneSlot(ui32 sceneId, const Camera& camera)
{
	if (sceneId >= SceneSlotCount)
	{
		return;
	}

	for (const RenderObject& object : m_sceneSlots[sceneId].renderObjects)
	{
		m_renderer.Draw(object, *m_shader, camera);
	}
}

void rsv::BaseRunner::Update(f32 deltaTime)
{
	m_cameraController.Update(deltaTime);
	UploadParsedModels();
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
					RenderSceneSlot(sceneId, m_camera);
				}

				if (m_viewportProgress != nullptr)
				{
					m_viewportProgress->Hide();
				}
			}
			else if (m_viewportProgress != nullptr)
			{
				const std::string detail = std::to_string(m_scenePanel->GetLoadedSceneCount()) + " / " + std::to_string(SceneSlotCount) + " scenes ready";
				m_viewportProgress->Show("Loading all scenes", m_scenePanel->GetOverallProgress(), detail);
			}
		}
		else
		{
			const int selected = m_scenePanel->GetSelectedScene();

			if (selected >= 0 && selected < static_cast<int>(SceneSlotCount))
			{
				const ui32 sceneId = static_cast<ui32>(selected);

				if (m_scenePanel->IsSceneLoaded(sceneId))
				{
					RenderSceneSlot(sceneId, m_camera);

					if (m_viewportProgress != nullptr)
					{
						m_viewportProgress->Hide();
					}
				}
				else if (m_scenePanel->IsSceneLoading(sceneId) && m_viewportProgress != nullptr)
				{
					m_viewportProgress->Show("Loading Scene " + std::to_string(sceneId + 1), m_scenePanel->GetSceneProgress(sceneId), "Streaming scene data...");
				}
				else if (m_viewportProgress != nullptr)
				{
					m_viewportProgress->Hide();
				}
			}
			else if (m_viewportProgress != nullptr)
			{
				m_viewportProgress->Hide();
			}
		}
	}

	m_uiManager.NewFrame();
	m_uiManager.RenderUI();
}