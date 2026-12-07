#pragma once
#include <RSV/UI/AUIElement.h>
#include <RSV/ImGui/imgui.h>

namespace rsv
{
	class UIFPSCounter final : public AUIElement
	{
		public:
			UIFPSCounter();
			UIFPSCounter(float fontScale, float padding, bool left);
			void Render() override;

		private:
			ImVec2 m_fpsPanelPos{};
			ImVec2 m_fpsPanelSize{};
			ImVec4 m_fpsTextColor{};

			float m_fontScale = 1;
			float m_padding = 10.0f;
			bool m_isOnLeft = true;
	};
}