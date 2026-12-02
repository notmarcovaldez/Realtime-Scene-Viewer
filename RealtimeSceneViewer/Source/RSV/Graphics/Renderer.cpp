#include <RSV/Graphics/Renderer.h>
#include <RSV/Graphics/RenderObject.h>
#include <RSV/Graphics/Mesh.h>
#include <RSV/Graphics/Shader.h>
#include <RSV/Scene/Camera.h>
#include <glad/glad.h>

using namespace rsv;

void rsv::Renderer::Initialize()
{
	glEnable(GL_DEPTH_TEST);
	glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
}

void rsv::Renderer::BeginFrame(i32 width, i32 height)
{
	glViewport(0, 0, width, height);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void rsv::Renderer::Draw(const RenderObject& object, const Shader& shader, const Camera& camera)
{
	if (object.mesh == nullptr || !object.mesh->IsUploaded())
	{
		return;
	}

	shader.Use();
	shader.SetMatrix4x4("model", object.model);
	shader.SetMatrix4x4("view", camera.GetViewMatrix());
	shader.SetMatrix4x4("projection", camera.GetProjectionMatrix());
	shader.SetVec3("color", object.color);

	object.mesh->Draw();
}
