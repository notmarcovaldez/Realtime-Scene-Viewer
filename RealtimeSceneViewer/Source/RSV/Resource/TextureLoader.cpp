#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <RSV/Resource/TextureLoader.h>

#include <iostream>
#include <windows.h>
#include <wincodec.h>

//This texture loader uses the built in windows image reader/decoders 
//Since GLFW would be considered an external library^^
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace rsv
{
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
		m_cache.clear();
	}
}