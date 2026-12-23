#pragma once

#include <map>
#include "MeshGeometry.h"
#include "Core/Foundation/Console.h"
#include <mutex>
#include <tuple>
#include "Resource/Texture.h"
#include "Rendering/Core/MaterialMap.h"
#include "Resource/CacheSettings.h"

class GPUMemoryManager
{
public:
	static GPUMemoryManager& Instance()
	{
		static GPUMemoryManager instance;
		return instance;
	}

	std::shared_ptr<Texture> LoadTexture(ID3D11Device* device, const std::string& path, bool forceRgb = false)
	{
		std::lock_guard lock(mutex);
		const auto key = std::make_tuple(device, CacheSettings::Key(path), forceRgb);
		auto& texture = textures[key];
		if (!texture) texture = std::make_shared<Texture>(device, path.c_str(), forceRgb);
		return texture;
	}

	std::shared_ptr<Texture> LoadTexture(ID3D11Device* device, const uint8_t* data, size_t size)
	{
		std::lock_guard lock(mutex);
		const auto key = std::make_pair(device, std::string(reinterpret_cast<const char*>(data), size));
		auto& texture = memoryTextures[key];
		if (!texture) texture = std::make_shared<Texture>(device, data, size);
		return texture;
	}

	std::shared_ptr<Texture> LoadTexture(ID3D11Device* device, UINT color)
	{
		std::lock_guard lock(mutex);
		auto& texture = colorTextures[std::make_pair(device, color)];
		if (!texture) texture = std::make_shared<Texture>(device, color);
		return texture;
	}

	std::shared_ptr<const MeshGeometry> CreateMeshGeometry(ID3D11Device* device,
		const void* vertices, UINT vertexBytes, const void* indices, UINT indexBytes)
	{
		if (!device || !vertices || !indices || !vertexBytes || !indexBytes)
			Console::LogThrow("GPU", "メッシュ形状が不正です");

		auto geometry = std::make_shared<MeshGeometry>();
		D3D11_BUFFER_DESC desc{};
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.ByteWidth = vertexBytes;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

		D3D11_SUBRESOURCE_DATA data{};
		data.pSysMem = vertices;
		geometry->vertexBuffer = std::make_shared<Gpu::VertexBuffer>(device, desc, &data);
		desc.ByteWidth = indexBytes;
		desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		data.pSysMem = indices;
		geometry->indexBuffer = std::make_shared<Gpu::IndexBuffer>(device, desc, &data);
		geometry->byteSize = static_cast<size_t>(vertexBytes) + indexBytes;

		std::lock_guard lock(mutex);
		std::erase_if(geometries, [](const auto& item) { return item.second.use_count() == 1; });
		geometries.emplace(nextGeometryId++, geometry);

		return geometry;
	}

	void ReleaseUnusedGeometry()
	{
		std::lock_guard lock(mutex);
		std::erase_if(geometries, [](const auto& item) { return item.second.use_count() == 1; });
	}

	size_t GetGeometryBytes()
	{
		std::lock_guard lock(mutex);
		size_t bytes = 0;
		for (const auto& [id, geometry] : geometries) bytes += geometry->byteSize;
		return bytes;
	}

	MaterialMap CloneMaterialParameters(const MaterialMap& source)
	{
		MaterialMap result;
		for (const auto& [name, value] : source.Get_values())
		{
			const auto* texture = std::get_if<MaterialTexture>(&value);
			if (!texture || !texture->view)
			{
				result.Set(name, value);
				continue;
			}
			MaterialTexture shared;
			shared.fileName = texture->fileName;
			shared.view = texture->view;
			shared.assigned = texture->assigned;
			{
				std::lock_guard lock(mutex);
				views.insert_or_assign(shared.view.Get(), shared.view);
			}
			result.Set(name, shared);
		}
		return result;
	}

	void InvalidateTexture(const std::string& path)
	{
		std::lock_guard lock(mutex);
		const auto key = CacheSettings::Key(path);
		std::erase_if(textures, [&](const auto& item) { return std::get<1>(item.first) == key; });
	}

	void Clear()
	{
		std::lock_guard lock(mutex);
		geometries.clear();
		textures.clear();
		memoryTextures.clear();
		views.clear();
		colorTextures.clear();
	}

private:
	GPUMemoryManager() = default;
	std::mutex mutex;
	uint64_t nextGeometryId = 1;
	std::map<uint64_t, std::shared_ptr<const MeshGeometry>> geometries;
	std::map<std::pair<ID3D11Device*, UINT>, std::shared_ptr<Texture>> colorTextures;
	std::map<std::tuple<ID3D11Device*, std::string, bool>, std::shared_ptr<Texture>> textures;
	std::map<std::pair<ID3D11Device*, std::string>, std::shared_ptr<Texture>> memoryTextures;
	std::map<ID3D11ShaderResourceView*, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> views;
};
