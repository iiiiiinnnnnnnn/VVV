#include "ImageData.h"
#include "Core/Foundation/Console.h"

#include "ResourceManager.h"
#include "ResourcePath.h"

ImageData::ImageData(const char* filename, bool forceRgb)
{
	if (!filename) Console::LogThrow("テクスチャのファイル名がありません");

	if (FAILED(LoadFile(ResourcePath::Path(filename), forceRgb)))
		Console::LogThrow(std::string("テクスチャの読み込みに失敗しました: ") + filename);
}

ImageData::ImageData(const uint8_t* data, size_t size)
{
	if (FAILED(LoadMemory(data, size))) Console::LogThrow("メモリからのテクスチャ読み込みに失敗しました");
}

HRESULT ImageData::PrepareImageDecoder()
{
	struct ComScope
	{
		HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		~ComScope()
		{
			if (SUCCEEDED(result)) CoUninitialize();
		}
	};
	thread_local const ComScope com;

	return com.result == RPC_E_CHANGED_MODE ? S_OK : com.result;
}

HRESULT ImageData::LoadFile(const std::filesystem::path& filepath, bool forceRgb)
{
	const HRESULT decoder = PrepareImageDecoder();
	if (FAILED(decoder)) return decoder;

	const auto& resources = ResourceManager::Instance();
	const std::filesystem::path resolved = ResourcePath::Path(
		resources.ResolveResourcePath(ResourcePath::Text(filepath), ResourceManager::ResourceType::Texture));
	const std::wstring extension = StringUtil::ToLower(resolved.extension().wstring());
	const std::wstring filename = resolved.wstring();

	if (extension == L".dds")
	{
		return DirectX::LoadFromDDSFile(filename.c_str(), DirectX::DDS_FLAGS_NONE, &metadata, image);
	}

	if (extension == L".tga")
	{
		return DirectX::LoadFromTGAFile(filename.c_str(), &metadata, image);
	}

	if (extension == L".hdr")
	{
		return DirectX::LoadFromHDRFile(filename.c_str(), &metadata, image);
	}

	return DirectX::LoadFromWICFile(
		filename.c_str(), forceRgb ? DirectX::WIC_FLAGS_FORCE_RGB : DirectX::WIC_FLAGS_NONE, &metadata, image);
}

HRESULT ImageData::LoadMemory(const uint8_t* data, size_t size)
{
	if (!data || !size) return E_INVALIDARG;

	const HRESULT decoder = PrepareImageDecoder();
	if (FAILED(decoder)) return decoder;

	// フォーマット毎に画像読み込み処理
	HRESULT hr = E_FAIL;

	// .tga
	{
		hr = DirectX::GetMetadataFromTGAMemory(data, size, metadata);
		if (SUCCEEDED(hr))
		{
			hr = DirectX::LoadFromTGAMemory(data, size, &metadata, image);
		}
	}
	// .dds
	if (FAILED(hr))
	{
		hr = DirectX::GetMetadataFromDDSMemory(data, size, DirectX::DDS_FLAGS_NONE, metadata);
		if (SUCCEEDED(hr))
		{
			hr = DirectX::LoadFromDDSMemory(data, size, DirectX::DDS_FLAGS_NONE, &metadata, image);
		}
	}
	// .hdr
	if (FAILED(hr))
	{
		hr = DirectX::GetMetadataFromHDRMemory(data, size, metadata);
		if (SUCCEEDED(hr))
		{
			hr = DirectX::LoadFromHDRMemory(data, size, &metadata, image);
		}
	}
	// .png, .jpg, .bmp, .tiff, .gif
	if (FAILED(hr))
	{
		hr = DirectX::GetMetadataFromWICMemory(data, size, DirectX::WIC_FLAGS_NONE, metadata);
		if (SUCCEEDED(hr))
		{
			hr = DirectX::LoadFromWICMemory(data, size, DirectX::WIC_FLAGS_NONE, &metadata, image);
		}
	}
	if (FAILED(hr))
	{
		return hr;
	}

	return hr;
}
