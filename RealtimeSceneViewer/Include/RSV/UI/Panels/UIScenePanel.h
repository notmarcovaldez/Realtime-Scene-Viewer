#pragma once
#include <RSV/UI/AUIElement.h>

namespace rsv {
    class UIScenePanel final : public AUIElement
    {
        public:
            UIScenePanel();
            void Render() override;
    };
}