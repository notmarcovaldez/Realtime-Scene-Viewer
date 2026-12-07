#include <RSV/UI/UIThreadProgress.h>
#include <RSV/ImGui/imgui.h>

namespace rsv
{
    UIThreadProgress::UIThreadProgress() : AUIElement("Thread Progress")
    {

    }

    UIThreadProgress::UIThreadProgress(float width, float padding, bool left) : AUIElement("Thread Progress"), m_width(width), m_padding(padding), m_isOnLeft(left)
    {

    }

    void UIThreadProgress::Render()
    {
        auto& threader = Threader::getInstance();

        if (!threader.hasActiveTasks())
            return;

        // Flags
        ImGuiWindowFlags progressFlags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav |
            ImGuiWindowFlags_NoMove;

        const ImGuiViewport* viewport = ImGui::GetMainViewport();

        ImVec2 workPosition = viewport->WorkPos;
        ImVec2 workSize = viewport->WorkSize;

        // Position
        float posX = m_isOnLeft ? workPosition.x + m_padding : workPosition.x + workSize.x - m_padding;

        float pivotX = m_isOnLeft ? 0.0f : 1.0f;

        ImGui::SetNextWindowPos(ImVec2(posX, workPosition.y + m_padding), ImGuiCond_Always, ImVec2(pivotX, 0.0f));

        ImGui::SetNextWindowBgAlpha(1.0f);

        if (ImGui::Begin("Thread Progress", nullptr, progressFlags))
        {
            float progress = threader.getProgress();

            ImGui::Text("Task Progress: %.1f%%", progress * 100.0f);
            ImGui::Text("Tasks: %d / %d", threader.getCompletedTasks(), threader.getTotalTasks());

            ImGui::ProgressBar(progress, ImVec2(m_width, 20.0f));
        }

        ImGui::End();
    }
}