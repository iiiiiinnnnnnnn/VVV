#pragma once

#include <map>
#include <tuple>
#include "MeshGeometry.h"
#include "Resource/Texture.h"
#include "Rendering/Core/MaterialMap.h"

class GPUMemoryManager
{
public:
	static GPUMemoryManager& Instance();

	std::shared_ptr<Texture> GetTexture(ID3D11Device* device, const std::string& path, bool forceRgb = false);
	std::shared_ptr<Texture> GetTexture(ID3D11Device* device, const uint8_t* data, size_t size);
	std::shared_ptr<Texture> GetTexture(ID3D11Device* device, UINT color);

	std::shared_ptr<const MeshGeometry> CreateMeshGeometry(ID3D11Device* device,
		const void* vertices, UINT vertexBytes, const void* indices, UINT indexBytes);

	MaterialMap CloneMaterialParameters(const MaterialMap& source);

	void InvalidateTexture(const std::string& path);
	void Clear();

private:
	GPUMemoryManager() = default;

	std::mutex mutex;
	std::map<std::pair<ID3D11Device*, UINT>, std::shared_ptr<Texture>> colorTextures;
	std::map<std::tuple<ID3D11Device*, std::string, bool>, std::shared_ptr<Texture>> textures;
	std::map<std::pair<ID3D11Device*, std::string>, std::shared_ptr<Texture>> memoryTextures;
};
