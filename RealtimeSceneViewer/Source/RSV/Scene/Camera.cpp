#include <RSV/Scene/Camera.h>

using namespace rsv;

rsv::Camera::Camera(const Vec3& position, const Vec3& target, f32 fov, f32 aspectRatio) :
	m_position(position), m_target(target), m_fov(fov), m_aspectRatio(aspectRatio)
{
}

void rsv::Camera::SetPosition(const Vec3& position)
{
	m_position = position;
}

Vec3 rsv::Camera::GetPosition() const noexcept
{
	return m_position;
}

void rsv::Camera::SetTarget(const Vec3& target)
{
	m_target = target;
}

Vec3 rsv::Camera::GetTarget() const noexcept
{
	return m_target;
}

void rsv::Camera::SetAspectRatio(f32 aspectRatio)
{
	m_aspectRatio = aspectRatio;
}

Matrix4x4 rsv::Camera::GetViewMatrix() const noexcept
{
	return Matrix4x4::LookAt(m_position, m_target, m_up);
}

Matrix4x4 rsv::Camera::GetProjectionMatrix() const noexcept
{
	return Matrix4x4::Perspective(m_fov, m_aspectRatio, m_nearPlane, m_farPlane);
}
