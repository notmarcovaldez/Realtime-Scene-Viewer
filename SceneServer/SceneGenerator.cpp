#include "SceneGenerator.h"
#include "SceneServer.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
	const std::array<std::string, 5> ExpectedModelNames{ "cat", "dog", "teapot", "stanford-bunny", "lucy" };

	std::filesystem::path GetExecutableDirectory()
	{
		std::wstring buffer(MAX_PATH, L'\0');
		const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (length == 0 || length >= static_cast<DWORD>(buffer.size()))
		{
			std::error_code error{};
			return std::filesystem::current_path(error);
		}

		buffer.resize(length);
		return std::filesystem::path{ buffer }.parent_path();
	}

	bool IsHeavyModel(const std::string& name)
	{
		return name == "lucy" || name == "stanford-bunny";
	}
}

rsv::server::SceneGenerator::SceneGenerator() = default;

bool rsv::server::SceneGenerator::LoadAssets(const std::filesystem::path& modelsDirectory)
{
	m_assets.clear();
	m_heavyAssets.clear();
	m_modelsDirectory = modelsDirectory;

	std::error_code error{};
	if (m_modelsDirectory.empty() || !std::filesystem::is_directory(m_modelsDirectory, error))
	{
		LogMessage("Could not find a usable Assets/Models directory");
		return false;
	}

	LogMessage("Scanning " + m_modelsDirectory.string());

	std::vector<std::string> names(ExpectedModelNames.begin(), ExpectedModelNames.end());
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator{ m_modelsDirectory, error })
	{
		if (error)
		{
			break;
		}

		if (!entry.is_regular_file())
		{
			continue;
		}

		if (entry.path().extension() != ".obj")
		{
			continue;
		}

		const std::string name = entry.path().stem().string();
		if (std::find(names.begin(), names.end(), name) == names.end())
		{
			names.push_back(name);
		}
	}

	for (const std::string& name : names)
	{
		LoadModel(name);
	}

	if (m_assets.empty())
	{
		LogMessage("No .obj models were loaded, the server cannot generate scenes");
		return false;
	}

	LogMessage("Loaded " + std::to_string(m_assets.size()) + " model(s), " + std::to_string(m_heavyAssets.size()) + " heavy");
	return true;
}

bool rsv::server::SceneGenerator::LoadModel(const std::string& name)
{
	const std::filesystem::path path = m_modelsDirectory / (name + ".obj");

	std::error_code error{};
	if (!std::filesystem::is_regular_file(path, error))
	{
		LogMessage("  missing " + path.string());
		return false;
	}

	std::ifstream stream{ path, std::ios::binary | std::ios::ate };
	if (!stream)
	{
		LogMessage("  could not open " + path.string());
		return false;
	}

	const std::streamoff size = stream.tellg();
	if (size <= 0)
	{
		LogMessage("  " + path.string() + " is empty");
		return false;
	}

	auto bytes = std::make_shared<std::vector<char>>(static_cast<std::size_t>(size));

	stream.seekg(0, std::ios::beg);
	if (!stream.read(bytes->data(), static_cast<std::streamsize>(bytes->size())))
	{
		LogMessage("  could not read " + path.string());
		return false;
	}

	ModelAsset asset{};
	asset.name = name;
	asset.path = path;
	asset.bytes = bytes;
	asset.heavy = IsHeavyModel(name);

	if (asset.heavy)
	{
		m_heavyAssets.push_back(m_assets.size());
	}

	LogMessage("  loaded " + name + ".obj (" + FormatBytes(bytes->size()) + ")");
	m_assets.push_back(std::move(asset));
	return true;
}

void rsv::server::SceneGenerator::GenerateScenes(std::uint32_t sceneCount)
{
	m_scenes.clear();

	if (m_assets.empty())
	{
		LogMessage("GenerateScenes called without any loaded model");
		return;
	}

	m_scenes.reserve(sceneCount);
	for (std::uint32_t sceneId = 0; sceneId < sceneCount; sceneId++)
	{
		m_scenes.push_back(GenerateScene(sceneId));
	}

	LogMessage("Pre-generated " + std::to_string(m_scenes.size()) + " scene(s)");
}

rsv::server::SceneDefinition rsv::server::SceneGenerator::GenerateScene(std::uint32_t sceneId)
{
	SceneDefinition scene{};
	scene.sceneId = sceneId;

	std::uniform_int_distribution<int> objectCountDistribution(
		static_cast<int>(MinObjectsPerScene),
		static_cast<int>(MaxObjectsPerScene));

	std::uniform_real_distribution<float> positionX(-8.0f, 8.0f);
	std::uniform_real_distribution<float> positionY(-3.0f, 3.0f);
	std::uniform_real_distribution<float> positionZ(-8.0f, 8.0f);
	std::uniform_real_distribution<float> rotation(0.0f, 360.0f);
	std::uniform_real_distribution<float> scale(0.9f, 2.4f);

	const int objectCount = std::min(objectCountDistribution(m_random), static_cast<int>(net::MaxSceneObjects));

	LogMessage("Scene " + std::to_string(sceneId) + ": " + std::to_string(objectCount) + " models");

	for (int index = 0; index < objectCount; index++)
	{
		//The first pick is always a heavy model so every scene visibly stresses the stream.
		const ModelAsset& asset = PickRandomAsset(index == 0);

		SceneObject object{};
		object.modelName = asset.name;
		object.bytes = asset.bytes;

		net::SetModelName(object.descriptor.modelName, asset.name);
		object.descriptor.position[0] = positionX(m_random);
		object.descriptor.position[1] = positionY(m_random);
		object.descriptor.position[2] = positionZ(m_random);
		object.descriptor.rotation[0] = rotation(m_random);
		object.descriptor.rotation[1] = rotation(m_random);
		object.descriptor.rotation[2] = rotation(m_random);
		object.descriptor.scale[0] = scale(m_random);
		object.descriptor.scale[1] = scale(m_random);
		object.descriptor.scale[2] = scale(m_random);
		object.descriptor.objByteSize = asset.bytes ? asset.bytes->size() : 0;

		scene.totalBytes += object.descriptor.objByteSize;

		std::ostringstream stream;
		stream
			<< "  " << asset.name << ".obj at ("
			<< object.descriptor.position[0] << ", " << object.descriptor.position[1] << ", " << object.descriptor.position[2] << ") rot ("
			<< object.descriptor.rotation[0] << ", " << object.descriptor.rotation[1] << ", " << object.descriptor.rotation[2] << ") scale ("
			<< object.descriptor.scale[0] << ", " << object.descriptor.scale[1] << ", " << object.descriptor.scale[2] << ")";
		LogMessage(stream.str());

		scene.objects.push_back(std::move(object));
	}

	return scene;
}

const rsv::server::ModelAsset& rsv::server::SceneGenerator::PickRandomAsset(bool preferHeavy)
{
	if (preferHeavy && !m_heavyAssets.empty())
	{
		std::uniform_int_distribution<std::size_t> heavyDistribution(0, m_heavyAssets.size() - 1);
		return m_assets[m_heavyAssets[heavyDistribution(m_random)]];
	}

	std::uniform_int_distribution<std::size_t> assetDistribution(0, m_assets.size() - 1);
	return m_assets[assetDistribution(m_random)];
}

std::filesystem::path rsv::server::SceneGenerator::ResolveModelsDirectory()
{
	namespace fs = std::filesystem;

	std::error_code error{};
	const fs::path workingDirectory = fs::current_path(error);

	std::array<fs::path, 2> roots{ workingDirectory, GetExecutableDirectory() };

	for (const fs::path& root : roots)
	{
		if (root.empty())
		{
			continue;
		}

		fs::path current = root;
		for (int depth = 0; depth < 6; depth++)
		{
			const std::array<fs::path, 2> candidates
			{
				current / "Assets" / "Models",
				current / "RealtimeSceneViewer" / "Assets" / "Models"
			};

			for (const fs::path& candidate : candidates)
			{
				if (fs::is_directory(candidate, error))
				{
					const fs::path canonical = fs::weakly_canonical(candidate, error);
					return canonical.empty() ? candidate : canonical;
				}
			}

			if (!current.has_parent_path() || current.parent_path() == current)
			{
				break;
			}

			current = current.parent_path();
		}
	}

	return {};
}
