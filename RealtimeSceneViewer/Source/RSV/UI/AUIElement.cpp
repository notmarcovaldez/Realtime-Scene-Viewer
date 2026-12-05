#include <RSV/UI/AUIElement.h>

#include <string>

namespace rsv {
    rsv::AUIElement::AUIElement(std::string name) : m_name(std::move(name)) {}

    rsv::AUIElement::~AUIElement() = default;

    const std::string& rsv::AUIElement::GetName() const noexcept
    {
        return m_name;
    }
}