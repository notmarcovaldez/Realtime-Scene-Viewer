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

			//Captures mouse and keyboard for ui elements if theyre pressed on, so it doesnt interfere with the inputs on the scene
			bool WantsToCaptureMouse() const noexcept;
			bool WantsToCaptureKeyboardInput() const noexcept;

			void AddUIElement(std::unique_ptr<AUIElement> uiElementToAdd);
			
			//DESTRUCTOR
			~UIManager();

		private:
			Window& m_window;
			std::vector<std::unique_ptr<AUIElement>> m_UIElements;
	};
}