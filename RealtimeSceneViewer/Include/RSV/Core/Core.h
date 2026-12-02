#pragma once
#include <cstdint>

#define rsv_disable_copy_and_move(Class)\
protected:\
	Class(const Class&) = delete;\
	Class& operator=(const Class&) = delete;\
	Class(Class&&) = delete;\
	Class& operator=(Class&&) = delete;

namespace rsv
{
	using f32 = float;
	using i32 = std::int32_t;
	using ui32 = std::uint32_t;

	///////////// CORE /////////////
	class BaseRunner;
	class Window;

	///////////// RENDERER /////////////
	class Renderer;
	class Shader;
	class Mesh;
	struct MeshData;
	struct RenderObject;

	///////////// RESOURCE /////////////
	class ObjLoader;

	///////////// SCENE /////////////
	class Camera;

	///////////// MATH /////////////
	class Vec3;
	class Matrix4x4;
}
