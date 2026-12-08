#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <RSV/Resource/TextureLoader.h>
#include <RSV/Threading/Threader.h>

#include <iostream>
#include <windows.h>
#include <wincodec.h>

//This texture loader uses the built in windows image reader/decoders 
//Since GLFW would be considered an external library^^
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace rsv
{
	//Image to read doesn't need locks since the images are separate from each other and dont interfere with each others reading
	ReadImage TextureLoader::ImageToRead(const std::string& filePath)
	{
		ReadImage result{};

		//Log error if the file path passed is non existent
		if (filePath.empty())
		{
			std::cerr << "[TextureLoader] File path is empty. Texture loading failed." << std::endl;
			return result;
		}

		//Logs error if the image cannot be converted / decoded
		i32 wideLen = MultiByteToWideChar(CP_UTF8, 0, filePath.c_str(), -1, nullptr, 0);
		if (wideLen <= 0)
		{
			std::cerr << "[TextureLoader] File path could not be converted to UTF-16: \"" << filePath << "\"\n";
			return result;
		}

		//Convert file path to UTF-16 (for windows API)
		std::wstring widePath(wideLen, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, filePath.c_str(), -1, widePath.data(), wideLen);

		//Prepare cleanup and initialize
		HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		bool COMInitialized = SUCCEEDED(hr);

		IWICImagingFactory* factory = nullptr;
		IWICBitmapDecoder* decoder = nullptr;
		IWICBitmapFrameDecode* frame = nullptr;
		IWICFormatConverter* converter = nullptr;

		auto cleanupWIC = [&]()
			{
				if (converter) converter->Release();
				if (frame)     frame->Release();
				if (decoder)   decoder->Release();
				if (factory)   factory->Release();
				if (COMInitialized) CoUninitialize();
			};

		//Builds the reading for images
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
			FAILED(factory->CreateDecoderFromFilename(widePath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) ||
			FAILED(decoder->GetFrame(0, &frame)) ||
			FAILED(factory->CreateFormatConverter(&converter)) ||
			FAILED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
		{
			cleanupWIC();
			return result;
		}

		//Extract now the image information (width, height, and pixels)
		UINT width = 0, height = 0;
		converter->GetSize(&width, &height);

		const UINT stride = width * 4;
		result.rgbaPixels.resize(static_cast<size_t>(stride) * height);

		if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(result.rgbaPixels.size()), result.rgbaPixels.data())))
		{
			cleanupWIC();
			return ReadImage{};
		}

		//Return the result of the image (if successful or not)
		result.width = static_cast<i32>(width);
		result.height = static_cast<i32>(height);

		cleanupWIC();
		return result;
	}

	std::shared_ptr<Texture> TextureLoader::LoadImageAsTexture(const std::string& filePath)
	{
		//Find the image if it already exists
		auto iterator = m_cache.find(filePath);
		if (iterator != m_cache.end())
		{
			if (auto existing = iterator->second.lock())
			{
				return existing;
			}
		}

		//Read image and make sure it exists
		ReadImage image = ImageToRead(filePath);
		if (!image.IsValid())
		{
			return nullptr;
		}

		//Create a texture using the Texture class
		auto texture = std::make_shared<Texture>(image.width, image.height, image.rgbaPixels.data());
		if (!texture->IsValid())
		{
			return nullptr;
		}

		m_cache[filePath] = texture;
		return texture;
	}

	void TextureLoader::LoadImageAsTextureAsync(const std::string& filePath, TextureLoadedCallback onLoaded)
	{
		//If the image already exists, then return
		auto iterator = m_cache.find(filePath);
		if (iterator != m_cache.end())
		{
			if (auto existing = iterator->second.lock())
			{
				if (onLoaded)
				{
					onLoaded(existing);
				}
				return;
			}
		}

		//Pass the loading of the textures onto a worker thread to not delay main thread tasks
		Threader::getInstance().addTask([queue = m_loadingQueue, filePath, callback = std::move(onLoaded)]() mutable
		{
			LoadingImage completedImage{};
			completedImage.filePath = filePath;
			completedImage.image = ImageToRead(filePath);
			completedImage.callback = std::move(callback);

			//Queue is a shared resource (or critical section) when loading the images since each image is placed on the queue for loading
			//Lock is removed when this function is finished
			std::lock_guard<std::mutex> lock{ queue->mutex };
			queue->images.push_back(std::move(completedImage));
		});
	}

	void TextureLoader::ProcessLoadedImages()
	{
		//Lock access to the loading queue so only one thread accesses it at a time
		std::vector<LoadingImage> loadedImages;
		{
			std::lock_guard<std::mutex> lock{ m_loadingQueue->mutex };
			//Allows faster loading
			loadedImages.swap(m_loadingQueue->images);
		}

		for (LoadingImage& item : loadedImages)
		{
			//Checks if the image first is valid
			if (!item.image.IsValid())
			{
				if (item.callback)
				{
					item.callback(nullptr);
				}
				continue;
			}

			//Checks if the image already exists
			std::shared_ptr<Texture> texture = nullptr;
			auto iterator = m_cache.find(item.filePath);
			if (iterator != m_cache.end())
			{
				texture = iterator->second.lock();
			}

			//If it doesnt exist, then create a texture using the image info 
			if (!texture)
			{
				texture = std::make_shared<Texture>(item.image.width, item.image.height, item.image.rgbaPixels.data());
				//If it is valid, then create the texture and store it in the cache
				if (texture->IsValid())
				{
					m_cache[item.filePath] = texture;
				}
				//If it is invalid, set it to null
				else
				{
					texture = nullptr;
				}
			}

			if (item.callback)
			{
				item.callback(texture);
			}
		}
	}

	void TextureLoader::ClearUnusedTextures()
	{
		for (auto iterator = m_cache.begin(); iterator != m_cache.end(); )
		{
			if (iterator->second.expired())
			{
				iterator = m_cache.erase(iterator);
			}
			else 
			{
				iterator++;
			}
		}
	}

	void TextureLoader::ClearCache()
	{
		//Ensure the calls are cleared
		{
			std::lock_guard<std::mutex> lock{ m_loadingQueue->mutex };
			m_loadingQueue->images.clear();
		}
		m_cache.clear();
	}

	TextureLoader::~TextureLoader()
	{
		ClearCache();
	}
}