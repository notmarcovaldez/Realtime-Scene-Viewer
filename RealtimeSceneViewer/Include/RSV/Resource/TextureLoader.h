#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Resource/Texture.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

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
		static ReadImage ImageToRead(const std::string& filePath);
		std::shared_ptr<Texture> LoadImageAsTexture(const std::string& filePath);

		void ClearUnusedTextures();
		void ClearCache();

	private:
		std::unordered_map<std::string, std::weak_ptr<Texture>> m_cache;
	};
}