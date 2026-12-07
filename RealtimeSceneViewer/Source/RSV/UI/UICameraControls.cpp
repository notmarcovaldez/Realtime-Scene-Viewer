#include <RSV/UI/UICameraControls.h>
#include <RSV/ImGui/imgui.h>

rsv::UICameraControls::UICameraControls()
	: AUIElement("Camera Controls")
{
}

void rsv::UICameraControls::Render()
{
	ImGui::Begin("Camera Controls");
	ImGui::End();
}
