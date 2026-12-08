#pragma once
#include <RSV/Core/Core.h>
#include <RSV/UI/AUIElement.h>
#include <string>

namespace rsv
{
	//Reusable centered progress panel drawn on top of the 3D viewport.
	//It owns no scene state: the caller pushes a title, a 0..1 progress and an optional detail line
	//through Show() and calls Hide() as soon as the work is done. Nothing is rendered while hidden
	//and the panel does not take mouse or keyboard input, so the render loop keeps running normally.
	class UIViewportProgress final : public AUIElement
	{
		public:
			UIViewportProgress();

			void Show(const std::string& title, f32 progress, const std::string& detail = {});
			void Hide() noexcept;

			void Render() override;

		private:
			std::string m_title{};
			std::string m_detail{};
			f32 m_progress{ 0.0f };
			bool m_visible{ false };
	};
}
