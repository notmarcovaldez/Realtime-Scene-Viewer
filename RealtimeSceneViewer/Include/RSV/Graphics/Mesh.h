#pragma once
#include <RSV/Core/Core.h>
#include <vector>

namespace rsv
{
	struct MeshData
	{
		std::vector<f32> vertices{};
		std::vector<ui32> indices{};
	};

	class Mesh
	{
		rsv_disable_copy_and_move(Mesh)

		public:
			static constexpr i32 FloatsPerVertex{ 6 };

			//CONSTRUCTOR
			explicit Mesh(MeshData&& data);

			//FUNCTIONS
			void Upload();
			void Draw() const;
			bool IsUploaded() const noexcept;

			static MeshData CreatePlaneData(f32 size);

			//DESTRUCTOR
			~Mesh();

		private:
			MeshData m_data{};
			ui32 m_vao{};
			ui32 m_vbo{};
			ui32 m_ebo{};
			i32 m_indexCount{};
			bool m_isUploaded{};
	};
}
