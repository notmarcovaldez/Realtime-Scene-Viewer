#include <RSV/UI/UIFPSCounter.h>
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
        ////////////// FPS COUNTER FLAGS //////////////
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

        ////////////// FPS COUNTER PANEL //////////////
        if (ImGui::Begin("FPS Counter", nullptr, fpsOverlayFlags))
        {
            //Font scale (size)
            ImGui::SetWindowFontScale(m_fontScale);

            ImGuiIO& io = ImGui::GetIO();
            float fps = io.Framerate;
            float fpsInMS = 1000.0f / io.Framerate;

            //FPS counter display and color
            if (fps >= 50.0f) m_fpsTextColor = ImVec4(0.15f, 0.75f, 0.15f, 1.0f); //Green
            else if (fps >= 30.0f) m_fpsTextColor = ImVec4(0.90f, 0.75f, 0.25f, 1.0f); //Yellow
            else m_fpsTextColor = ImVec4(0.75f, 0.15f, 0.15f, 1.0f); //Red

            ImGui::TextWrapped("FPS:");
            ImGui::SameLine();
            ImGui::TextColored(m_fpsTextColor, "%.2f", fps);
            ImGui::SameLine();
            ImGui::TextColored(m_fpsTextColor, "(%.2f ms)", fpsInMS);

            //Right click on the context window to move the FPS counter
            if (ImGui::BeginPopupContextWindow())
            {
                if (ImGui::MenuItem("Position Left", nullptr, m_isOnLeft))   m_isOnLeft = true;
                if (ImGui::MenuItem("Position Right", nullptr, !m_isOnLeft)) m_isOnLeft = false;
                ImGui::EndPopup();
            }

            //Get the window position and size
            m_fpsPanelPos= ImGui::GetWindowPos();
            m_fpsPanelSize = ImGui::GetWindowSize();
        }

        ImGui::End();

        ////////////// CAM CONTROLS FLAGS //////////////
        //Matches the controls size with fps panel
        float cameraControlsPosX = m_isOnLeft ? m_fpsPanelPos.x : (m_fpsPanelPos.x + m_fpsPanelSize.x);
        ImGui::SetNextWindowPos(ImVec2(cameraControlsPosX, m_fpsPanelPos.y + m_fpsPanelSize.y + (m_padding / 2.0f)), ImGuiCond_Always, ImVec2(pivotX, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(m_fpsPanelSize.x, 0.0f), ImGuiCond_Always);

        ImGuiWindowFlags cameraControlsFlags =
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_AlwaysAutoResize;

        ////////////// CAM CONTROLS PANEL //////////////
        if (ImGui::Begin("Camera Controls", nullptr, cameraControlsFlags))
        {
            //Movement Controls
            ImGui::TextWrapped("[W]: Move Forward");
            ImGui::TextWrapped("[A]: Move Left");
            ImGui::TextWrapped("[S]: Move Backward");
            ImGui::TextWrapped("[D]: Move Right");
            ImGui::TextWrapped("[CTRL]: Move Down");
            ImGui::TextWrapped("[SPACE]: Move Up");

            //Rotation (Look) Controls
            ImGui::TextWrapped("[HOLD RIGHT CLICK]: Look");
            ImGui::TextWrapped("[SCROLL]: Zoom In/Out");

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