#pragma once
#include <RSV/Core/Core.h>
#include <numbers>

namespace rsv
{
	namespace MathUtility
	{
		inline auto PI = std::numbers::pi_v<f32>;
		inline f32 ToRadians(f32 degrees) noexcept
		{
			return degrees * (PI / 180.0f);
		}
	}
}
