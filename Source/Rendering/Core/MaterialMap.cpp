#include "MaterialMap.h"
#include "Core/Foundation/Console.h"
#include "Rendering/Memory/GPUMemoryManager.h"

#include <DirectXTex.h>

#include "Resource/ResourcePath.h"
#include "Resource/ResourceManager.h"

void MaterialTexture::Load(ID3D11Device* device, const std::filesystem::path& directory)
{
	if (view) return;

	if (!dds.empty()) view = GPUMemoryManager::Instance().LoadTexture(device, dds.data(), dds.size())->Get_shaderResourceView();
	else if (!fileName.empty())
	{
		const auto relative = ResourcePath::Path(fileName);
		const auto path = relative.is_relative() && *relative.begin() == "Resources"
			? ResourceManager::ResolveSourcePath(relative) : directory / relative;
		view = GPUMemoryManager::Instance().LoadTexture(device, ResourcePath::Text(path), true)->Get_shaderResourceView();
	}
	if (view) assigned = true;
}

std::vector<uint8_t> MaterialTexture::CaptureDDS() const
{
	if (!view) return {};

	Microsoft::WRL::ComPtr<ID3D11Resource> resource;
	Microsoft::WRL::ComPtr<ID3D11Device> device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
	view->GetResource(resource.GetAddressOf());
	view->GetDevice(device.GetAddressOf());
	device->GetImmediateContext(context.GetAddressOf());
	DirectX::ScratchImage image;
	if (FAILED(DirectX::CaptureTexture(device.Get(), context.Get(), resource.Get(), image)))
		Console::LogThrow("マテリアルテクスチャの取得に失敗しました");
	DirectX::Blob blob;
	if (FAILED(DirectX::SaveToDDSMemory(image.GetImages(), image.GetImageCount(), image.GetMetadata(), DirectX::DDS_FLAGS_NONE, blob)))
		Console::LogThrow("マテリアルテクスチャの保存に失敗しました");
	const auto* begin = static_cast<const uint8_t*>(blob.GetBufferPointer());

	return {begin, begin + blob.GetBufferSize()};
}
