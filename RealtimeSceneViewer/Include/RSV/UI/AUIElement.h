#pragma once
#include <string>

namespace rsv {
    class AUIElement {
        public:
            virtual ~AUIElement();
            virtual void Render() = 0;

            const std::string& GetName() const noexcept;

        protected:
            explicit AUIElement(std::string name);

        private:
            std::string m_name;
    };
}