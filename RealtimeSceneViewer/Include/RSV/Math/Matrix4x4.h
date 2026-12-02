#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/Vec3.h>
#include <cmath>

namespace rsv
{
	class Matrix4x4
	{
		public:
			//CONSTRUCTOR
			Matrix4x4() = default;

			//FUNCTIONS
			static Matrix4x4 Identity() noexcept
			{
				Matrix4x4 matrix{};

				matrix.m_data[0][0] = 1.0f;
				matrix.m_data[1][1] = 1.0f;
				matrix.m_data[2][2] = 1.0f;
				matrix.m_data[3][3] = 1.0f;

				return matrix;
			}

			static Matrix4x4 Translate(const Vec3& translation) noexcept
			{
				Matrix4x4 matrix = Matrix4x4::Identity();

				matrix.m_data[3][0] = translation.x;
				matrix.m_data[3][1] = translation.y;
				matrix.m_data[3][2] = translation.z;

				return matrix;
			}

			static Matrix4x4 Scale(const Vec3& scale) noexcept
			{
				Matrix4x4 matrix{};

				matrix.m_data[0][0] = scale.x;
				matrix.m_data[1][1] = scale.y;
				matrix.m_data[2][2] = scale.z;
				matrix.m_data[3][3] = 1.0f;

				return matrix;
			}

			static Matrix4x4 RotationX(f32 radians) noexcept
			{
				f32 cosine = std::cos(radians);
				f32 sine = std::sin(radians);

				Matrix4x4 matrix = Matrix4x4::Identity();

				matrix.m_data[1][1] = cosine;
				matrix.m_data[1][2] = sine;
				matrix.m_data[2][1] = -sine;
				matrix.m_data[2][2] = cosine;

				return matrix;
			}

			static Matrix4x4 RotationY(f32 radians) noexcept
			{
				f32 cosine = std::cos(radians);
				f32 sine = std::sin(radians);

				Matrix4x4 matrix = Matrix4x4::Identity();

				matrix.m_data[0][0] = cosine;
				matrix.m_data[0][2] = -sine;
				matrix.m_data[2][0] = sine;
				matrix.m_data[2][2] = cosine;

				return matrix;
			}

			static Matrix4x4 Perspective(f32 fov, f32 aspectRatio, f32 nearPlane, f32 farPlane) noexcept
			{
				f32 focalLength = 1.0f / std::tan(fov / 2.0f);

				Matrix4x4 matrix{};

				matrix.m_data[0][0] = focalLength / aspectRatio;
				matrix.m_data[1][1] = focalLength;
				matrix.m_data[2][2] = (farPlane + nearPlane) / (nearPlane - farPlane);
				matrix.m_data[2][3] = -1.0f;
				matrix.m_data[3][2] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);

				return matrix;
			}

			static Matrix4x4 LookAt(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept
			{
				Vec3 forward = Vec3::Normalize(target - eye);
				Vec3 right = Vec3::Normalize(Vec3::Cross(forward, up));
				Vec3 cameraUp = Vec3::Cross(right, forward);

				Matrix4x4 matrix = Matrix4x4::Identity();

				matrix.m_data[0][0] = right.x;
				matrix.m_data[1][0] = right.y;
				matrix.m_data[2][0] = right.z;

				matrix.m_data[0][1] = cameraUp.x;
				matrix.m_data[1][1] = cameraUp.y;
				matrix.m_data[2][1] = cameraUp.z;

				matrix.m_data[0][2] = -forward.x;
				matrix.m_data[1][2] = -forward.y;
				matrix.m_data[2][2] = -forward.z;

				matrix.m_data[3][0] = -Vec3::Dot(right, eye);
				matrix.m_data[3][1] = -Vec3::Dot(cameraUp, eye);
				matrix.m_data[3][2] = Vec3::Dot(forward, eye);

				return matrix;
			}

			Matrix4x4 operator*(const Matrix4x4& rightHandSide) const noexcept
			{
				Matrix4x4 result{};

				for (i32 column = 0; column < 4; column++)
				{
					for (i32 row = 0; row < 4; row++)
					{
						f32 sum = 0.0f;
						for (i32 k = 0; k < 4; k++)
						{
							sum += m_data[k][row] * rightHandSide.m_data[column][k];
						}
						result.m_data[column][row] = sum;
					}
				}

				return result;
			}

			Vec3 TransformPoint(const Vec3& point) const noexcept
			{
				return Vec3
				{
					m_data[0][0] * point.x + m_data[1][0] * point.y + m_data[2][0] * point.z + m_data[3][0],
					m_data[0][1] * point.x + m_data[1][1] * point.y + m_data[2][1] * point.z + m_data[3][1],
					m_data[0][2] * point.x + m_data[1][2] * point.y + m_data[2][2] * point.z + m_data[3][2]
				};
			}

			//GETTERS
			const f32* GetData() const noexcept
			{
				return &m_data[0][0];
			}

		private:
			//Stored as m_data[column][row], the same layout glUniformMatrix4fv reads
			f32 m_data[4][4]{};
	};
}
