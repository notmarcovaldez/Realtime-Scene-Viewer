#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/Vec3.h>
#include <RSV/Math/Matrix4x4.h>
#include <string>

namespace rsv
{
	class Shader
	{
		rsv_disable_copy_and_move(Shader)

		public:
			//CONSTRUCTOR
			Shader(const std::string& vertexPath, const std::string& fragmentPath);

			//FUNCTIONS
			void Use() const;
			void SetMatrix4x4(const std::string& name, const Matrix4x4& value) const;
			void SetVec3(const std::string& name, const Vec3& value) const;

			//DESTRUCTOR
			~Shader();

		private:
			std::string ReadFile(const std::string& path) const;
			ui32 Compile(ui32 type, const std::string& source) const;

		private:
			ui32 m_programID{};
	};
}
