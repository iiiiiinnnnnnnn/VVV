#include "Texture.h"
#include "Core/Foundation/Console.h"
#include "Rendering/Memory/GPUMemoryManager.h"

#include "ImageData.h"

#if defined(_DEV)
#include "CacheBuilder.h"
#endif
#include "Rendering/Core/Graphics.h"
#include "ResourceManager.h"
#include "ResourcePath.h"
#include "EmbeddedResources.h"

Texture::Texture(ID3D11Device* device, const Color& color)
	: Texture(device, (static_cast<UINT>(color.A() * 255) << 24) | (static_cast<UINT>(color.B() * 255) << 16) |
						  (static_cast<UINT>(color.G() * 255) << 8) | static_cast<UINT>(color.R() * 255))
{
}

Texture::Texture(ID3D11Device* device, const char* filename, bool forceRgb)
{
	try
	{
		*this = Texture(device, ImageData(filename, forceRgb));
	}
	catch (const std::exception&)
	{
		LoadErrorTexture(device);
	}
}

Texture::Texture(ID3D11Device* device, const uint8_t* data, size_t size)
{
	try
	{
		*this = Texture(device, ImageData(data, size));
	}
	catch (const std::exception&)
	{
		LoadErrorTexture(device);
	}
}

void Texture::LoadErrorTexture(ID3D11Device* device)
{
	const auto data = ResourceManager::LoadEmbeddedResource(IDR_ERROR_TEXTURE);
	*this = Texture(device, ImageData(data.data(), data.size()));
}

Texture::Texture(ID3D11Device* device, const ImageData& image)
{
	if (!device) Console::LogThrow("テクスチャ用デバイスがありません");

	const auto& pixels = image.Get_image();
	if (FAILED(DirectX::CreateShaderResourceView(device, pixels.GetImages(), pixels.GetImageCount(),
			image.Get_metadata(), shaderResourceView.GetAddressOf())))
		Console::LogThrow("テクスチャビューの作成に失敗しました");

	Microsoft::WRL::ComPtr<ID3D11Resource> resource;
	shaderResourceView->GetResource(resource.GetAddressOf());
	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	if (FAILED(resource.As(&texture))) Console::LogThrow("テクスチャが2Dではありません");

	texture->GetDesc(&texture2dDesc);
}

Texture::Texture(ID3D11Device* device, UINT color)
	: Texture(device,
		  D3D11_TEXTURE2D_DESC{
			  1, 1, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0},
		  D3D11_SUBRESOURCE_DATA{&color, sizeof(color), 0})
{
}

Texture::Texture(ID3D11Device* device, const D3D11_TEXTURE2D_DESC& description, const D3D11_SUBRESOURCE_DATA& data)
	: texture2dDesc(description)
{
	if (!device) Console::LogThrow("テクスチャ用デバイスがありません");

	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	if (FAILED(device->CreateTexture2D(&description, &data, texture.GetAddressOf())) ||
		FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, shaderResourceView.GetAddressOf())))
		Console::LogThrow("テクスチャの作成に失敗しました");
}

Texture::Texture(ID3D11ShaderResourceView* shaderResourceView, const D3D11_TEXTURE2D_DESC& texture2dDesc)
	: shaderResourceView(shaderResourceView), texture2dDesc(texture2dDesc)
{
}

std::shared_ptr<Texture> Texture::Clone() const
{
	return std::make_shared<Texture>(*this);
}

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
				if (FAILED(CacheBuilder::CreateDDSCache(loadPath, ddsPath)))
					Console::LogThrow("DDSキャッシュの作成に失敗しました");
#else
				Console::LogThrow("DDS cacheが見つかりません");
#endif
			}

			loadPath = ddsPath;
		}

		const auto texture = GPUMemoryManager::Instance().LoadTexture(device, ResourcePath::Text(loadPath));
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

void Texture::Copy(ID3D11DeviceContext* context, ID3D11Texture2D* destination, ID3D11Texture2D* source)
{
	context->CopyResource(destination, source);
}

void Texture::Update(
	ID3D11DeviceContext* context, ID3D11Texture2D* texture, const void* data, UINT rowPitch, UINT depthPitch)
{
	context->UpdateSubresource(texture, 0, nullptr, data, rowPitch, depthPitch);
}
