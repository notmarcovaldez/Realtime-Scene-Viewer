#pragma once
#include <RSV/UI/AUIElement.h>
#include <string>

namespace rsv {
    class UIScenePanel final : public AUIElement
    {
        public:
            UIScenePanel();
            void Render() override;
    };
}