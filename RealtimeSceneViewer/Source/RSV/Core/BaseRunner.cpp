#include <RSV/Core/BaseRunner.h>
#include <RSV/Math/MathUtility.h>
#include <RSV/Resource/ObjLoader.h>

//Libraries
#include <iostream>
#include <windows.h>
#include <RSV/ImGui/imgui.h>
//#include <RSV/ImGui/imgui_impl_glfw.h>
#include <RSV/ImGui/imgui_impl_opengl3.h>
#include <RSV/ImGui/imgui_impl_win32.h>

using namespace rsv;

rsv::BaseRunner::BaseRunner() :
	m_window(WindowWidth, WindowHeight, "Realtime Scene Viewer"),
	m_camera({ 0.0f, 4.0f, 9.0f }, { 0.0f, 1.0f, 0.0f }, MathUtility::ToRadians(45.0f), m_window.GetAspectRatio())
{
	m_renderer.Initialize();
	m_shader = std::make_unique<Shader>("Assets/Shaders/basic.vert", "Assets/Shaders/basic.frag");
	CreateScene();
	m_window.Show();

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	//Win32 Initialize
	ImGui_ImplWin32_Init(static_cast<HWND>(m_window.GetHandle()));

	//OpenGL Initialize
	ImGui_ImplOpenGL3_Init("#version 330");

	ImGui::StyleColorsClassic();
	//ImGui::StyleColorsDark();
	//Docking windows intialize
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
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
}
