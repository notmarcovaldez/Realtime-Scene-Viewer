#pragma once

#include <RSV/UI/AUIElement.h>
#include <RSV/Threading/Threader.h>

namespace rsv
{
	class UIThreadProgress final : public AUIElement
	{
        public:
            UIThreadProgress();
            UIThreadProgress(float width, float padding, bool left);

            void Render() override;

        private:
            float m_width = 250.0f;
            float m_padding = 10.0f;
            bool m_isOnLeft = true;
	};
}