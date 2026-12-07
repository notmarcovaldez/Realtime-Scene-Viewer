#include <RSV/UI/UIManager.h>

//Libraries for IMGUI
#include <windows.h>
#include <RSV/ImGui/imgui.h>
#include <RSV/ImGui/imgui_impl_opengl3.h>
#include <RSV/ImGui/imgui_impl_win32.h>

rsv::UIManager::UIManager(Window& window) :
	m_window(window)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	//REMOVED since it was creating another panel
	//io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

	ImGui::StyleColorsClassic();
	//ImGui::StyleColorsDark();
	
	//Initialize Windows32 with IMGUI
	ImGui_ImplWin32_InitForOpenGL(static_cast<HWND>(m_window.GetHandle()));
	//Initialize OpenGL3 with IMGUI
	ImGui_ImplOpenGL3_Init("#version 330");
}

void rsv::UIManager::NewFrame()
{
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
}

void rsv::UIManager::RenderUI()
{
	ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

	for (size_t i = 0; i < m_UIElements.size(); ++i)
	{
		m_UIElements[i]->Render();
	}

	ImGui::Render();
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

	//This only matters if multiple viewports are enabled
	ImGuiIO& io = ImGui::GetIO();
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		HDC backup_current_hdc = wglGetCurrentDC();
		HGLRC backup_current_context = wglGetCurrentContext();

		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();

		wglMakeCurrent(backup_current_hdc, backup_current_context);
	}
}

bool rsv::UIManager::WantsToCaptureMouse() const noexcept
{
	return ImGui::GetIO().WantCaptureMouse;
}

bool rsv::UIManager::WantsToCaptureKeyboardInput() const noexcept
{
	return ImGui::GetIO().WantTextInput;
}

void rsv::UIManager::AddUIElement(std::unique_ptr<AUIElement> uiElementToAdd)
{
	m_UIElements.push_back(std::move(uiElementToAdd));
}

rsv::UIManager::~UIManager()
{
	if (ImGui::GetCurrentContext() != nullptr)
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
	}
}
