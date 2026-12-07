#pragma once
#include <RSV/UI/AUIElement.h>

namespace rsv{
	class UICameraControls final : public AUIElement
	{
	public:
		UICameraControls();
		void Render() override;
	};
}