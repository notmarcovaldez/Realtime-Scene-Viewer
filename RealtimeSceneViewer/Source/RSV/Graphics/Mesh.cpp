#include <RSV/Graphics/Mesh.h>
#include <glad/glad.h>
#include <utility>

using namespace rsv;

rsv::Mesh::Mesh(MeshData&& data) : m_data(std::move(data))
{
}

void rsv::Mesh::Upload()
{
	if (m_isUploaded)
	{
		return;
	}

	glGenVertexArrays(1, &m_vao);
	glGenBuffers(1, &m_vbo);
	glGenBuffers(1, &m_ebo);

	glBindVertexArray(m_vao);

	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	glBufferData(GL_ARRAY_BUFFER, m_data.vertices.size() * sizeof(f32), m_data.vertices.data(), GL_STATIC_DRAW);

	//The ebo binding is saved in the vao, so bind it while the vao is bound
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_data.indices.size() * sizeof(ui32), m_data.indices.data(), GL_STATIC_DRAW);

	const i32 stride = Mesh::FloatsPerVertex * sizeof(f32);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(f32)));
	glEnableVertexAttribArray(1);

	glBindVertexArray(0);

	m_indexCount = (i32)m_data.indices.size();
	m_isUploaded = true;

	//Clear alone keeps the memory, swapping actually frees it
	std::vector<f32>().swap(m_data.vertices);
	std::vector<ui32>().swap(m_data.indices);
}

void rsv::Mesh::Draw() const
{
	if (!m_isUploaded)
	{
		return;
	}

	glBindVertexArray(m_vao);
	glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
}

bool rsv::Mesh::IsUploaded() const noexcept
{
	return m_isUploaded;
}

MeshData rsv::Mesh::CreatePlaneData(f32 size)
{
	f32 half = size / 2.0f;

	MeshData data{};
	data.vertices =
	{
		-half, 0.0f,  half, 0.0f, 1.0f, 0.0f,
		 half, 0.0f,  half, 0.0f, 1.0f, 0.0f,
		 half, 0.0f, -half, 0.0f, 1.0f, 0.0f,
		-half, 0.0f, -half, 0.0f, 1.0f, 0.0f
	};
	data.indices = { 0, 1, 2, 0, 2, 3 };
	return data;
}

rsv::Mesh::~Mesh()
{
	if (!m_isUploaded)
	{
		return;
	}

	glDeleteVertexArrays(1, &m_vao);
	glDeleteBuffers(1, &m_vbo);
	glDeleteBuffers(1, &m_ebo);
}
