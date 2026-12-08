#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Resource/Texture.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <mutex>

namespace rsv
{
	//Image to read 
	struct ReadImage
	{
		i32 width{ 0 };
		i32 height{ 0 };
		std::vector<ui8> rgbaPixels;

		//Function to check if the image to be loaded is a valid image
		bool IsValid() const noexcept 
		{ 
			return width > 0 && height > 0 && !rgbaPixels.empty(); 
		}
	};

	class TextureLoader
	{
	public:
		//CONSTRUCTOR
		TextureLoader() = default;

		//FUNCTIONS
		//For loading the image
		static ReadImage ImageToRead(const std::string& filePath);
		std::shared_ptr<Texture> LoadImageAsTexture(const std::string& filePath);

		//FUNCTIONS
		//For threading
		using TextureLoadedCallback = std::function<void(std::shared_ptr<Texture>)>;
		void LoadImageAsTextureAsync(const std::string& filePath, TextureLoadedCallback onLoaded);
		void ProcessLoadedImages();

		void ClearUnusedTextures();
		void ClearCache();

		//DESTRUCTOR
		~TextureLoader();

	private:
		//For threading, info of an image to be loaded
		struct LoadingImage
		{
			std::string filePath;
			ReadImage image;
			TextureLoadedCallback callback;
		};

		//The queue of the images with a mutex for threading
		struct LoadingQueue
		{
			std::mutex mutex;
			std::vector<LoadingImage> images;
		};

		std::shared_ptr<LoadingQueue> m_loadingQueue{ std::make_shared<LoadingQueue>() };
		std::unordered_map<std::string, std::weak_ptr<Texture>> m_cache;
	};
}