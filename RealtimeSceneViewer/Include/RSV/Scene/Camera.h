#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/Vec3.h>
#include <RSV/Math/Matrix4x4.h>

namespace rsv
{
	class Camera
	{
		public:
			//CONSTRUCTOR
			Camera(const Vec3& position, const Vec3& target, f32 fov, f32 aspectRatio);

			//GETTERS AND SETTERS
			void SetPosition(const Vec3& position);
			Vec3 GetPosition() const noexcept;

			void SetTarget(const Vec3& target);
			Vec3 GetTarget() const noexcept;
			void SetAspectRatio(f32 aspectRatio);

			Matrix4x4 GetViewMatrix() const noexcept;
			Matrix4x4 GetProjectionMatrix() const noexcept;

		private:
			Vec3 m_position{};
			Vec3 m_target{};
			Vec3 m_up{ 0.0f, 1.0f, 0.0f };
			f32 m_fov{};
			f32 m_nearPlane{ 0.1f };
			f32 m_farPlane{ 100.0f };
			f32 m_aspectRatio{ 1.0f };
	};
}
