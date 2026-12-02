#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/Vec3.h>
#include <RSV/Math/Matrix4x4.h>

namespace rsv
{
	struct RenderObject
	{
		Mesh* mesh{};
		Matrix4x4 model{ Matrix4x4::Identity() };
		Vec3 color{ 1.0f };
	};
}
