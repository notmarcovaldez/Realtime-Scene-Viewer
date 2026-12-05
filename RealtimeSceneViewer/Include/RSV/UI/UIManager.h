#pragma once

#include <RSV/Window/Window.h>
#include <RSV/UI/AUIElement.h>
#include <vector>
#include <memory>

namespace rsv
{
	class UIManager
	{
		public:
			//CONSTRUCTOR
			explicit UIManager(Window& window);

			//FUNCTIONS
			void NewFrame();
			void RenderUI();

			void AddUIElement(std::unique_ptr<AUIElement> uiElementToAdd);
			
			//DESTRUCTOR
			~UIManager();

		private:
			Window& m_window;
			std::vector<std::unique_ptr<AUIElement>> m_UIElements;
	};
}