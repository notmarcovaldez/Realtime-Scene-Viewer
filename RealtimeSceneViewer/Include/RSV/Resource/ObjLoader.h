#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Graphics/Mesh.h>
#include <RSV/Math/Vec3.h>
#include <RSV/Math/Matrix4x4.h>
#include <string>
#include <vector>

namespace tinyobj
{
	class ObjReader;
}

namespace rsv
{
	class ObjLoader
	{
		public:
			//FUNCTIONS
			static MeshData Load(const std::string& path, const Matrix4x4& orientation = Matrix4x4::Identity());
			static MeshData LoadFromMemory(const std::string& objText, const std::string& name, const Matrix4x4& orientation = Matrix4x4::Identity());

		private:
			static MeshData BuildMeshData(const tinyobj::ObjReader& reader, const std::string& path, const Matrix4x4& orientation);
			static void CompactVertices(std::vector<Vec3>& positions, std::vector<ui32>& indices);
			static std::vector<Vec3> ComputeNormals(const std::vector<Vec3>& positions, const std::vector<ui32>& indices);
			static void Normalize(std::vector<Vec3>& positions, const std::string& path);
	};
}
