#pragma once
#include <RSV/Core/Core.h>
#include <cmath>

namespace rsv
{
	class Vec3
	{
		public:
			//CONSTRUCTOR
			Vec3() = default;
			Vec3(f32 all) : x(all), y(all), z(all)
			{
			}
			Vec3(f32 _x, f32 _y, f32 _z) : x(_x), y(_y), z(_z)
			{
			}

			//FUNCTIONS
			Vec3 operator+(const Vec3& rightHandSide) const
			{
				return Vec3{ x + rightHandSide.x, y + rightHandSide.y, z + rightHandSide.z };
			}

			Vec3 operator-(const Vec3& rightHandSide) const
			{
				return Vec3{ x - rightHandSide.x, y - rightHandSide.y, z - rightHandSide.z };
			}

			Vec3 operator*(f32 scalar) const
			{
				return Vec3{ x * scalar, y * scalar, z * scalar };
			}

			Vec3& operator+=(const Vec3& rightHandSide)
			{
				x += rightHandSide.x;
				y += rightHandSide.y;
				z += rightHandSide.z;

				return *this;
			}

			Vec3& operator-=(const Vec3& rightHandSide)
			{
				x -= rightHandSide.x;
				y -= rightHandSide.y;
				z -= rightHandSide.z;

				return *this;
			}

			static f32 Dot(const Vec3& a, const Vec3& b)
			{
				return a.x * b.x + a.y * b.y + a.z * b.z;
			}

			static Vec3 Cross(const Vec3& a, const Vec3& b)
			{
				return Vec3
				{
					a.y * b.z - a.z * b.y,
					a.z * b.x - a.x * b.z,
					a.x * b.y - a.y * b.x
				};
			}

			static Vec3 Normalize(const Vec3& vector)
			{
				f32 lengthSquared = Dot(vector, vector);

				if (lengthSquared == 0.0f)
				{
					return Vec3{ 0.0f };
				}

				f32 inverseLength = 1.0f / std::sqrt(lengthSquared);

				return Vec3
				{
					vector.x * inverseLength,
					vector.y * inverseLength,
					vector.z * inverseLength
				};
			}

		public:
			f32 x{};
			f32 y{};
			f32 z{};
	};
}
