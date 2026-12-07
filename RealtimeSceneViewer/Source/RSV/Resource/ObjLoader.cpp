#define TINYOBJLOADER_IMPLEMENTATION
#include <tinyobjloader/tiny_obj_loader.h>
#include <RSV/Resource/ObjLoader.h>
#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace rsv;

MeshData rsv::ObjLoader::Load(const std::string& path, const Matrix4x4& orientation)
{
	tinyobj::ObjReaderConfig config{};
	config.triangulate = true;
	config.vertex_color = false;

	tinyobj::ObjReader reader{};
	if (!reader.ParseFromFile(path, config))
	{
		throw std::runtime_error("Could not load model " + path + "\n" + reader.Error() + "Check that the Assets folder was copied next to the exe");
	}

	return BuildMeshData(reader, path, orientation);
}

MeshData rsv::ObjLoader::LoadFromMemory(const std::string& objText, const std::string& name, const Matrix4x4& orientation)
{
	tinyobj::ObjReaderConfig config{};
	config.triangulate = true;
	config.vertex_color = false;

	tinyobj::ObjReader reader{};
	if (!reader.ParseFromString(objText, "", config))
	{
		throw std::runtime_error("Could not parse streamed model " + name + "\n" + reader.Error());
	}

	return BuildMeshData(reader, name, orientation);
}

MeshData rsv::ObjLoader::BuildMeshData(const tinyobj::ObjReader& reader, const std::string& path, const Matrix4x4& orientation)
{
	if (!reader.Warning().empty())
	{
		std::cerr << "Warning in " << path << "\n" << reader.Warning() << std::endl;
	}

	const tinyobj::attrib_t& attrib = reader.GetAttrib();
	const size_t vertexCount = attrib.vertices.size() / 3;

	std::vector<Vec3> positions{};
	positions.reserve(vertexCount);
	for (size_t i = 0; i < vertexCount; i++)
	{
		positions.push_back(Vec3{ attrib.vertices[i * 3], attrib.vertices[i * 3 + 1], attrib.vertices[i * 3 + 2] });
	}

	std::vector<ui32> indices{};
	for (const tinyobj::shape_t& shape : reader.GetShapes())
	{
		for (ui32 faceSize : shape.mesh.num_face_vertices)
		{
			if (faceSize != 3)
			{
				throw std::runtime_error("Model has a face that is not a triangle " + path);
			}
		}

		for (const tinyobj::index_t& index : shape.mesh.indices)
		{
			if (index.vertex_index < 0 || (size_t)index.vertex_index >= vertexCount)
			{
				throw std::runtime_error("Model has a vertex index out of range " + path);
			}
			indices.push_back((ui32)index.vertex_index);
		}
	}

	if (indices.empty())
	{
		throw std::runtime_error("Model has no triangles " + path);
	}

	CompactVertices(positions, indices);

	for (Vec3& position : positions)
	{
		position = orientation.TransformPoint(position);
	}

	std::vector<Vec3> normals = ComputeNormals(positions, indices);
	Normalize(positions, path);

	MeshData data{};
	data.vertices.reserve(positions.size() * Mesh::FloatsPerVertex);
	for (size_t i = 0; i < positions.size(); i++)
	{
		data.vertices.insert(data.vertices.end(), { positions[i].x, positions[i].y, positions[i].z, normals[i].x, normals[i].y, normals[i].z });
	}
	data.indices = std::move(indices);

	return data;
}

void rsv::ObjLoader::CompactVertices(std::vector<Vec3>& positions, std::vector<ui32>& indices)
{
	//Some files have vertices no face uses, they would throw off the bounds
	const ui32 unused = std::numeric_limits<ui32>::max();
	std::vector<ui32> remap(positions.size(), unused);
	std::vector<Vec3> compacted{};
	compacted.reserve(positions.size());

	for (ui32& index : indices)
	{
		if (remap[index] == unused)
		{
			remap[index] = (ui32)compacted.size();
			compacted.push_back(positions[index]);
		}
		index = remap[index];
	}

	positions = std::move(compacted);
}

std::vector<Vec3> rsv::ObjLoader::ComputeNormals(const std::vector<Vec3>& positions, const std::vector<ui32>& indices)
{
	std::vector<Vec3> normals(positions.size(), Vec3{ 0.0f });

	for (size_t i = 0; i < indices.size(); i += 3)
	{
		const Vec3& a = positions[indices[i]];
		const Vec3& b = positions[indices[i + 1]];
		const Vec3& c = positions[indices[i + 2]];

		//Not normalized on purpose, bigger faces count more
		Vec3 faceNormal = Vec3::Cross(b - a, c - a);
		normals[indices[i]] += faceNormal;
		normals[indices[i + 1]] += faceNormal;
		normals[indices[i + 2]] += faceNormal;
	}

	for (Vec3& normal : normals)
	{
		normal = Vec3::Normalize(normal);
		if (Vec3::Dot(normal, normal) == 0.0f)
		{
			normal = Vec3{ 0.0f, 1.0f, 0.0f };
		}
	}

	return normals;
}

void rsv::ObjLoader::Normalize(std::vector<Vec3>& positions, const std::string& path)
{
	Vec3 minimum{ std::numeric_limits<f32>::max() };
	Vec3 maximum{ std::numeric_limits<f32>::lowest() };

	for (const Vec3& position : positions)
	{
		minimum = Vec3{ std::min(minimum.x, position.x), std::min(minimum.y, position.y), std::min(minimum.z, position.z) };
		maximum = Vec3{ std::max(maximum.x, position.x), std::max(maximum.y, position.y), std::max(maximum.z, position.z) };
	}

	f32 height = maximum.y - minimum.y;
	if (height <= 0.0f)
	{
		throw std::runtime_error("Model has no height " + path);
	}

	f32 scale = 1.0f / height;
	f32 centerX = (minimum.x + maximum.x) / 2.0f;
	f32 centerZ = (minimum.z + maximum.z) / 2.0f;

	for (Vec3& position : positions)
	{
		position = Vec3{ (position.x - centerX) * scale, (position.y - minimum.y) * scale, (position.z - centerZ) * scale };
	}
}
