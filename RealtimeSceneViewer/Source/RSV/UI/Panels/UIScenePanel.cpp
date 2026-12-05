#include <RSV/UI/Panels/UIScenePanel.h>
#include <RSV/ImGui/imgui.h>

namespace rsv 
{
    UIScenePanel::UIScenePanel()
        : AUIElement("Scenes")
    {
    }

    void UIScenePanel::Render()
    {
        ImGui::Begin("Scenes");
        ImGui::End();
    }
}