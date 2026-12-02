#pragma once
#include <RSV/Core/Core.h>

namespace rsv
{
	class Renderer
	{
		public:
			//FUNCTIONS
			void Initialize();
			void BeginFrame(i32 width, i32 height);
			void Draw(const RenderObject& object, const Shader& shader, const Camera& camera);
	};
}
