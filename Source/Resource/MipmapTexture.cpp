#include "MipmapTexture.h"
#include "Core/Foundation/Console.h"
#include "Rendering/Memory/GPUMemoryManager.h"

#if defined(_DEV)
#include "CacheBuilder.h"
#endif
#include "Rendering/Core/Graphics.h"
#include "ResourceManager.h"
#include "ResourcePath.h"
#include "EmbeddedResources.h"
#include "Texture.h"

MipmapTexture::MipmapTexture(const char* filename)
{
	Load(filename);
}

bool MipmapTexture::Load(const char* filename)
{
	auto* device = Game::Graphics::Instance().GetDevice();
	sourceFilePath.clear();
	loadedFilePath.clear();
	try
	{
		if (!filename) Console::LogThrow("テクスチャのファイル名がありません");

		sourceFilePath = ResourcePath::Text(ResourcePath::Path(filename).lexically_normal());
		std::filesystem::path loadPath = ResourcePath::Path(
			ResourceManager::Instance().ResolveResourcePath(filename, ResourceManager::ResourceType::Texture));
		if (StringUtil::ToLower(loadPath.extension().wstring()) != L".dds")
		{
			auto ddsPath = loadPath;
			ddsPath.replace_extension(".dds");
			if (!std::filesystem::exists(ddsPath))
			{
#if defined(_DEV)
				// DDSキャッシュ作成
				if (FAILED(CacheBuilder::CreateDDSCache(loadPath, ddsPath)))
					Console::LogThrow("DDSキャッシュの作成に失敗しました");
#else
				Console::LogThrow("DDS cacheが見つかりません");
#endif
			}

			loadPath = ddsPath;
		}

		const auto texture = GPUMemoryManager::Instance().GetTexture(device, ResourcePath::Text(loadPath));
		shaderResourceView = texture->Get_shaderResourceView();
		texture2dDesc = texture->Get_texture2dDesc();
		loadedFilePath = ResourcePath::Text(loadPath);

		return true;
	}
	catch (const std::exception&)
	{
		const auto data = ResourceManager::LoadEmbeddedResource(IDR_ERROR_TEXTURE);
		Texture fallback(device, data.data(), data.size());
		shaderResourceView = fallback.Get_shaderResourceView();
		texture2dDesc = fallback.Get_texture2dDesc();

		return false;
	}
}
