#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Math/MathUtility.h>
#include <RSV/Math/Matrix4x4.h>
#include <RSV/Math/Vec3.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

//Client side data transfer objects produced by RSV::NetworkClient.
//DownloadedModelInstance keeps the raw .obj bytes the server streamed so the caller can hand
//them straight to ObjLoader::Load without any further parsing or conversion.
namespace rsv
{
	namespace network_detail
	{
		//Matrix4x4 has no RotationZ helper yet, build one from the existing rotations:
		//Rx(+90) * Ry(angle) * Rx(-90) rotates around the same axis Ry uses after Rx(-90)
		//maps Y onto -Z, which produces a Z rotation of exactly 'radians'.
		inline Matrix4x4 RotationZMatrix(f32 radians) noexcept
		{
			constexpr f32 quarterTurn = 1.57079632679489661923f;

			return Matrix4x4::RotationX(quarterTurn)
				* Matrix4x4::RotationY(radians)
				* Matrix4x4::RotationX(-quarterTurn);
		}
	}

	enum class ConnectionState
	{
		Disconnected,
		Connected,
		Reconnecting
	};

	inline const char* ConnectionStateName(ConnectionState state) noexcept
	{
		switch (state)
		{
			case ConnectionState::Connected: return "Connected";
			case ConnectionState::Reconnecting: return "Reconnecting";
			default: return "Disconnected";
		}
	}

	struct DownloadedModelInstance
	{
		std::string modelName{};			//Stem of the model file, e.g. "lucy"
		std::vector<char> objData{};		//Bytes exactly as they are stored in Assets/Models
		Vec3 position{};
		Vec3 rotationDegrees{};				//X, Y and Z in degrees, the engine uses radians
		Vec3 scale{ 1.0f };

		//Writes the model bytes to directory/<modelName>.obj and returns the path.
		//The returned path can be passed directly to ObjLoader::Load. Empty path means the write failed.
		std::filesystem::path WriteObjToFile(const std::filesystem::path& directory) const
		{
			std::string safeName = std::filesystem::path{ modelName }.filename().string();
			if (safeName.empty())
			{
				safeName = "model";
			}

			std::error_code error{};
			std::filesystem::create_directories(directory, error);

			const std::filesystem::path path = directory / (safeName + ".obj");
			std::ofstream stream{ path, std::ios::binary | std::ios::trunc };
			if (!stream)
			{
				return {};
			}

			if (!objData.empty())
			{
				stream.write(objData.data(), static_cast<std::streamsize>(objData.size()));
			}

			if (!stream)
			{
				return {};
			}

			return path;
		}

		//Translate * rotateX * rotateY * rotateZ * scale, matching how BaseRunner places models.
		Matrix4x4 BuildModelMatrix() const
		{
			return Matrix4x4::Translate(position)
				* Matrix4x4::RotationX(MathUtility::ToRadians(rotationDegrees.x))
				* Matrix4x4::RotationY(MathUtility::ToRadians(rotationDegrees.y))
				* network_detail::RotationZMatrix(MathUtility::ToRadians(rotationDegrees.z))
				* Matrix4x4::Scale(scale);
		}
	};

	struct DownloadedScene
	{
		ui32 sceneId{};
		std::uint64_t totalBytes{};
		std::vector<DownloadedModelInstance> models{};
	};
}
