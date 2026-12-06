#pragma once
#include <RSV/UI/AUIElement.h>

namespace rsv
{
	class UIFPSCounter final : public AUIElement
	{
		public:
			UIFPSCounter();
			UIFPSCounter(float fontScale, float padding, bool left);
			void Render() override;

		private:
			float m_fontScale = 1;
			float m_padding = 10.0f;
			bool m_isOnLeft = true;
	};
}