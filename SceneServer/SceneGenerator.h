#pragma once
#include <RSV/Network/NetworkProtocol.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace rsv::server
{
	//One .obj file loaded once and shared by every scene that references it.
	struct ModelAsset
	{
		std::string name{};
		std::filesystem::path path{};
		std::shared_ptr<const std::vector<char>> bytes{};
		bool heavy{ false };
	};

	struct SceneObject
	{
		std::string modelName{};
		std::shared_ptr<const std::vector<char>> bytes{};
		net::SceneObjectDesc descriptor{};
	};

	struct SceneDefinition
	{
		std::uint32_t sceneId{};
		std::vector<SceneObject> objects{};
		std::uint64_t totalBytes{};
	};

	//Scans Assets/Models and pre-generates the randomized scenes that are streamed to clients.
	class SceneGenerator
	{
		public:
			static constexpr std::uint32_t DefaultSceneCount{ 5 };
			static constexpr std::uint32_t MinObjectsPerScene{ 6 };
			static constexpr std::uint32_t MaxObjectsPerScene{ 12 };

			SceneGenerator();

			//Loads every .obj in modelsDirectory. Missing models are reported but do not abort the load.
			bool LoadAssets(const std::filesystem::path& modelsDirectory);

			//Builds sceneCount scenes, each with MinObjectsPerScene..MaxObjectsPerScene models,
			//at least one heavy model and randomized transforms.
			void GenerateScenes(std::uint32_t sceneCount = DefaultSceneCount);

			const std::vector<SceneDefinition>& GetScenes() const noexcept
			{
				return m_scenes;
			}

			const std::vector<ModelAsset>& GetAssets() const noexcept
			{
				return m_assets;
			}

			const std::filesystem::path& GetModelsDirectory() const noexcept
			{
				return m_modelsDirectory;
			}

			//Looks for Assets/Models next to the working directory, next to the exe and in the
			//RealtimeSceneViewer project folder while walking up from both locations.
			static std::filesystem::path ResolveModelsDirectory();

		private:
			bool LoadModel(const std::string& name);
			SceneDefinition GenerateScene(std::uint32_t sceneId);
			const ModelAsset& PickRandomAsset(bool preferHeavy);

			std::vector<ModelAsset> m_assets{};
			std::vector<std::size_t> m_heavyAssets{};
			std::vector<SceneDefinition> m_scenes{};
			std::filesystem::path m_modelsDirectory{};
			std::mt19937 m_random{ std::random_device{}() };
	};
}
