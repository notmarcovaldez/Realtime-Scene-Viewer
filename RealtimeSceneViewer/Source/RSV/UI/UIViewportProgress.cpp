#include <RSV/UI/UIViewportProgress.h>
#include <RSV/ImGui/imgui.h>
#include <algorithm>
#include <cstdio>

namespace
{
	constexpr float BarWidth = 520.0f;
	constexpr float BarHeight = 32.0f;
	constexpr float MaxTitleFontScale = 1.5f;
}

rsv::UIViewportProgress::UIViewportProgress() :
	AUIElement("Viewport Progress")
{
}

void rsv::UIViewportProgress::Show(const std::string& title, f32 progress, const std::string& detail)
{
	m_title = title;
	m_detail = detail;
	m_progress = std::clamp(progress, 0.0f, 1.0f);
	m_visible = true;
}

void rsv::UIViewportProgress::Hide() noexcept
{
	m_visible = false;
}

void rsv::UIViewportProgress::Render()
{
	if (!m_visible)
	{
		return;
	}

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const ImVec2 center
	{
		viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
		viewport->WorkPos.y + viewport->WorkSize.y * 0.5f
	};

	ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowBgAlpha(0.88f);

	const ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoDecoration |
		ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoInputs |
		ImGuiWindowFlags_NoDocking;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 22.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);

	if (ImGui::Begin("##ViewportProgress", nullptr, flags))
	{
		ImGui::SetWindowFontScale(MaxTitleFontScale);
		ImGui::TextUnformatted(m_title.c_str());
		ImGui::SetWindowFontScale(1.0f);

		if (!m_detail.empty())
		{
			ImGui::TextDisabled("%s", m_detail.c_str());
		}

		char percentText[32];
		std::snprintf(percentText, sizeof percentText, "%.0f%%", m_progress * 100.0f);

		ImGui::ProgressBar(m_progress, ImVec2(BarWidth, BarHeight), percentText);
	}

	ImGui::End();
	ImGui::PopStyleVar(2);
}
