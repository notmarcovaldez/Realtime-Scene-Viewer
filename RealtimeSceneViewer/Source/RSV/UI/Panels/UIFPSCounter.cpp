#include <RSV/UI/Panels/UIFPSCounter.h>
#include <RSV/ImGui/imgui.h>

namespace rsv
{
    UIFPSCounter::UIFPSCounter()
        : AUIElement("FPS Counter")
    {
    }

    UIFPSCounter::UIFPSCounter(float fontScale, float padding, bool left)
        : AUIElement("FPS Counter"), m_fontScale(fontScale), m_padding(padding), m_isOnLeft(left)
    {
    }

    void UIFPSCounter::Render()
    {
        //Flags
        ImGuiWindowFlags fpsOverlayFlags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav |
            ImGuiWindowFlags_NoMove;

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImVec2 workPosition = viewport->WorkPos;
        ImVec2 workSize = viewport->WorkSize;

        //Position of the FPS Counter
        float posX = m_isOnLeft ? (workPosition.x + m_padding) : (workPosition.x + workSize.x - m_padding);
        float pivotX = m_isOnLeft ? 0.0f : 1.0f;

        ImGui::SetNextWindowPos(ImVec2(posX, workPosition.y + m_padding), ImGuiCond_Always, ImVec2(pivotX, 0.0f));

        //Transparency of background
        ImGui::SetNextWindowBgAlpha(1.0f);

        //Window itself
        if (ImGui::Begin("FPS Counter", nullptr, fpsOverlayFlags))
        {
            //Font scale (size)
            ImGui::SetWindowFontScale(m_fontScale);
            
            ImGuiIO& io = ImGui::GetIO();
            //FPS counter display
            ImGui::Text("FPS: %.2f (%.2f ms)", io.Framerate, 1000.0f / io.Framerate);
        
            //Right click on the context window to move the FPS counter
            if (ImGui::BeginPopupContextWindow())
            {
                if (ImGui::MenuItem("Position Left", nullptr, m_isOnLeft))   m_isOnLeft = true;
                if (ImGui::MenuItem("Position Right", nullptr, !m_isOnLeft)) m_isOnLeft = false;
                ImGui::EndPopup();
            }
        }

        ImGui::End();
    }
}