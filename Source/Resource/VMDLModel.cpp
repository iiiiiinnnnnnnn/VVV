#include "VMDLModel.h"
#include "Core/Foundation/Console.h"
#include "Rendering/Memory/GPUMemoryManager.h"
#include "Rendering/Core/MaterialManager.h"

#include <ProfileKit/ProfileKit.h>
#include <charconv>
#include <cstring>
#include <initializer_list>
#include <numeric>

#include "Rendering/Core/PBRRenderParams.h"
#include "ResourceManager.h"
#include "ResourcePath.h"
#include "GLTFImporter.h"
#include "Texture.h"
#include "MeshCache.h"
#include "Rendering/Core/Graphics.h"

namespace
{

std::string ToUpperAscii(std::string value)
{
	std::transform(
		value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
	return value;
}

// ノード名とマテリアル名からGLB内で安定するメッシュキーを作る
std::vector<std::string> BuildMeshBindingKeys(const std::vector<VMDLModel::Mesh>& meshes,
	const std::vector<VMDLModel::Node>& nodes, const std::vector<VMDLModel::Material>& materials)
{
	std::unordered_map<std::string, int> occurrences;
	std::vector<std::string> keys;
	keys.reserve(meshes.size());

	for (const auto& mesh : meshes)
	{
		const std::string nodeName = mesh.nodeIndex >= 0 && mesh.nodeIndex < static_cast<int>(nodes.size())
										 ? nodes[mesh.nodeIndex].name
										 : std::string{};
		const std::string materialName =
			mesh.materialIndex >= 0 && mesh.materialIndex < static_cast<int>(materials.size())
				? materials[mesh.materialIndex].name
				: std::string{};
		const std::string base = std::to_string(nodeName.size()) + ':' + nodeName + '|' +
								 std::to_string(materialName.size()) + ':' + materialName;
		const int occurrence = occurrences[base]++;
		keys.push_back(base + '|' + std::to_string(occurrence));
	}

	return keys;
}

std::string NormalizeNodeMatchName(std::string_view value)
{
	std::string normalized;
	normalized.reserve(value.size());

	for (const unsigned char c : value)
	{
		if (c >= 0x80) normalized.push_back(static_cast<char>(c));
		else if (std::isalnum(c)) normalized.push_back(static_cast<char>(std::toupper(c)));
	}

	return normalized;
}

bool HasNodeSide(const std::string& name, bool left)
{
	const std::string upper = ToUpperAscii(name);
	const char* longSide = left ? "LEFT" : "RIGHT";
	const char shortSide = left ? 'L' : 'R';
	if (upper.find(longSide) != std::string::npos) return true;

	const std::array<std::string, 6> patterns = {
		std::string("_") + shortSide + "_",
		std::string(".") + shortSide + ".",
		std::string("-") + shortSide + "-",
		std::string(1, shortSide) + "_",
		std::string(1, shortSide) + ".",
		std::string(1, shortSide) + "-",
	};

	for (const std::string& pattern : patterns)
	{
		if (upper.starts_with(pattern) || upper.find(pattern) != std::string::npos) return true;
	}
	if (upper.ends_with(std::string("_") + shortSide) || upper.ends_with(std::string(".") + shortSide) ||
		upper.ends_with(std::string("-") + shortSide))
		return true;
	return name.find(reinterpret_cast<const char*>(left ? "左" : "右")) != std::string::npos;
}

bool HasNodeRegion(const std::string& name, bool front)
{
	const std::string normalized = NormalizeNodeMatchName(name);
	if (front)
	{
		return normalized.find("FRONT") != std::string::npos || normalized.find("FORE") != std::string::npos ||
			   name.find(reinterpret_cast<const char*>("前")) != std::string::npos;
	}

	return normalized.find("BACK") != std::string::npos || normalized.find("HIND") != std::string::npos ||
		   normalized.find("REAR") != std::string::npos ||
		   name.find(reinterpret_cast<const char*>("後")) != std::string::npos;
}

int FindBestIkNode(const std::vector<VMDLModel::Node>& nodes, std::initializer_list<const char*> keywords, int side,
	int region, int preferredParent, int legNumber = 0)
{
	int bestIndex = -1;
	int bestScore = -1;

	for (int nodeIndex = 0; nodeIndex < static_cast<int>(nodes.size()); ++nodeIndex)
	{
		const auto& node = nodes[nodeIndex];
		const std::string normalized = NormalizeNodeMatchName(node.name);

		int score = -1;
		int priority = static_cast<int>(keywords.size());

		for (const char* keyword : keywords)
		{
			const std::string normalizedKeyword = NormalizeNodeMatchName(keyword);
			if (!normalizedKeyword.empty() && normalized.find(normalizedKeyword) != std::string::npos)
				score = std::max(score, priority * 20 + static_cast<int>(normalizedKeyword.size()));
			--priority;
		}
		if (score < 0) continue;

		if (side != 0)
		{
			const bool expectedSide = HasNodeSide(node.name, side < 0);
			const bool oppositeSide = HasNodeSide(node.name, side > 0);
			if (oppositeSide && !expectedSide) continue;
			if (expectedSide) score += 100;
		}
		if (region != 0)
		{
			const bool expectedRegion = HasNodeRegion(node.name, region < 0);
			const bool oppositeRegion = HasNodeRegion(node.name, region > 0);
			if (oppositeRegion && !expectedRegion) continue;
			if (expectedRegion) score += 60;
		}
		if (legNumber > 0)
		{
			const std::string number = std::to_string(legNumber);
			if (normalized.find("LEG" + number) != std::string::npos ||
				normalized.find(number + "LEG") != std::string::npos)
				score += 80;
		}
		if (preferredParent >= 0)
		{
			if (node.parentIndex == preferredParent) score += 120;
			else
			{
				int parentIndex = node.parentIndex;

				while (
					parentIndex >= 0 && parentIndex < static_cast<int>(nodes.size()) && parentIndex != preferredParent)
					parentIndex = nodes[parentIndex].parentIndex;
				if (parentIndex == preferredParent) score += 40;
			}
		}
		if (score > bestScore)
		{
			bestScore = score;
			bestIndex = nodeIndex;
		}
	}

	return bestIndex;
}

bool AssignIkNodeReference(std::string& target, const std::vector<VMDLModel::Node>& nodes, int nodeIndex)
{
	if (nodeIndex < 0 || nodeIndex >= static_cast<int>(nodes.size())) return false;

	const std::string reference = std::to_string(nodeIndex) + ":" + nodes[nodeIndex].name;
	if (target == reference) return false;

	target = reference;

	return true;
}
} // namespace

void VMDLModel::BuildEmbeddedDDSFromFileOrSRV(ID3D11Device* device, const std::filesystem::path& dirpath,
	const std::string& textureFileName, ID3D11ShaderResourceView* srv, std::vector<uint8_t>& outDDS)
{
	outDDS.clear();

	if (!textureFileName.empty())
	{
		std::filesystem::path texturePath = dirpath / ResourcePath::Path(textureFileName);

		HRESULT hr = ConvertTextureFileToDDSBytes(texturePath, outDDS);
		if (SUCCEEDED(hr) && !outDDS.empty())
		{
			return;
		}
	}

	if (srv != nullptr)
	{
		HRESULT hr = ConvertSRVToDDSBytes(device, srv, outDDS);
		if (SUCCEEDED(hr) && !outDDS.empty())
		{
			return;
		}
	}

	outDDS.clear();
}

void VMDLModel::SplitMetalnessRoughnessTexture(Material& material)
{
	if (material.parameters.GetTexture("metalnessRoughnessMap").dds.empty()) return;

	DirectX::ScratchImage source, rgba;
	DirectX::TexMetadata metadata{};
	if (FAILED(DirectX::LoadFromDDSMemory(material.parameters.GetTexture("metalnessRoughnessMap").dds.data(),
			material.parameters.GetTexture("metalnessRoughnessMap").dds.size(), DirectX::DDS_FLAGS_NONE, &metadata,
			source)))
		Console::LogThrow("読み込んだPBRテクスチャのデコードに失敗しました");
	if (metadata.dimension != DirectX::TEX_DIMENSION_TEXTURE2D || metadata.arraySize != 1)
		Console::LogThrow("PBRテクスチャは2D画像である必要があります");
	HRESULT result = S_OK;
	if (DirectX::IsCompressed(metadata.format))
		result =
			DirectX::Decompress(source.GetImages(), source.GetImageCount(), metadata, DXGI_FORMAT_R8G8B8A8_UNORM, rgba);
	else if (metadata.format != DXGI_FORMAT_R8G8B8A8_UNORM)
		result = DirectX::Convert(source.GetImages(), source.GetImageCount(), metadata, DXGI_FORMAT_R8G8B8A8_UNORM,
			DirectX::TEX_FILTER_DEFAULT, 0.0f, rgba);
	else rgba = std::move(source);
	if (FAILED(result)) Console::LogThrow("読み込んだPBRテクスチャの変換に失敗しました");

	const auto extract = [&](size_t channel, std::vector<uint8_t>& bytes, std::string& name, const char* suffix) {
		if (!bytes.empty() || !name.empty()) return;

		DirectX::ScratchImage scalar;
		if (FAILED(scalar.Initialize2D(DXGI_FORMAT_R8_UNORM, metadata.width, metadata.height, 1, metadata.mipLevels)))
			Console::LogThrow("PBRチャンネルテクスチャの確保に失敗しました");
		for (size_t mip = 0; mip < metadata.mipLevels; ++mip)
		{
			const auto* input = rgba.GetImage(mip, 0, 0);
			const auto* output = scalar.GetImage(mip, 0, 0);

			for (size_t y = 0; y < input->height; ++y)
				for (size_t x = 0; x < input->width; ++x)
					output->pixels[y * output->rowPitch + x] = input->pixels[y * input->rowPitch + x * 4 + channel];
		}

		DirectX::Blob blob;
		if (FAILED(DirectX::SaveToDDSMemory(
				scalar.GetImages(), scalar.GetImageCount(), scalar.GetMetadata(), DirectX::DDS_FLAGS_NONE, blob)))
			Console::LogThrow("PBRチャンネルテクスチャのエンコードに失敗しました");
		const auto* begin = static_cast<const uint8_t*>(blob.GetBufferPointer());
		bytes.assign(begin, begin + blob.GetBufferSize());
		name = material.name + suffix;
	};
	extract(2, material.parameters.GetTexture("metalnessMap").dds,
		material.parameters.GetTexture("metalnessMap").fileName, "_metalness.dds");
	extract(1, material.parameters.GetTexture("roughnessMap").dds,
		material.parameters.GetTexture("roughnessMap").fileName, "_roughness.dds");
	material.parameters.GetTexture("metalnessRoughnessMap").dds.clear();
	material.parameters.GetTexture("metalnessRoughnessMap").dds.shrink_to_fit();
	material.parameters.GetTexture("metalnessRoughnessMap").fileName.clear();
}

std::vector<uint8_t> VMDLModel::PackMetalnessRoughnessTexture(const Material& material)
{
	const bool metal = material.parameters.GetTexture("metalnessMap").assigned ||
					   !material.parameters.GetTexture("metalnessMap").dds.empty();
	const bool rough = material.parameters.GetTexture("roughnessMap").assigned ||
					   !material.parameters.GetTexture("roughnessMap").dds.empty();
	if (!metal && !rough) return material.parameters.GetTexture("metalnessRoughnessMap").dds;

	std::array<DirectX::ScratchImage, 3> images;
	const std::vector<uint8_t>* bytes[] = {&material.parameters.GetTexture("metalnessRoughnessMap").dds,
		&material.parameters.GetTexture("metalnessMap").dds, &material.parameters.GetTexture("roughnessMap").dds};
	ID3D11ShaderResourceView* views[] = {nullptr, material.parameters.GetTexture("metalnessMap").view.Get(),
		material.parameters.GetTexture("roughnessMap").view.Get()};
	const bool enabled[] = {!bytes[0]->empty(), metal, rough};
	size_t width = 1, height = 1;

	for (size_t i = 0; i < images.size(); ++i)
	{
		if (!enabled[i]) continue;

		std::vector<uint8_t> captured;

		const auto* data = bytes[i];
		if (data->empty())
		{
			if (FAILED(ConvertSRVToDDSBytes(Game::Graphics::Instance().GetDevice(), views[i], captured)))
				Console::LogThrow("PBRテクスチャの取得に失敗しました");
			data = &captured;
		}

		DirectX::ScratchImage source;
		if (FAILED(DirectX::LoadFromDDSMemory(data->data(), data->size(), DirectX::DDS_FLAGS_NONE, nullptr, source)))
			Console::LogThrow("PBRテクスチャのデコードに失敗しました");
		const auto* image = source.GetImage(0, 0, 0);
		HRESULT result = S_OK;
		if (image->format == DXGI_FORMAT_R8G8B8A8_UNORM) images[i] = std::move(source);
		else if (DirectX::IsCompressed(image->format))
			result = DirectX::Decompress(*image, DXGI_FORMAT_R8G8B8A8_UNORM, images[i]);
		else
			result = DirectX::Convert(*image, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, 0.0f, images[i]);
		if (FAILED(result)) Console::LogThrow("PBRテクスチャの変換に失敗しました");

		width = std::max(width, images[i].GetMetadata().width);
		height = std::max(height, images[i].GetMetadata().height);
	}

	for (size_t i = 0; i < images.size(); ++i)
	{
		if (!enabled[i]) continue;
		if (images[i].GetMetadata().width == width && images[i].GetMetadata().height == height) continue;

		DirectX::ScratchImage resized;
		if (FAILED(DirectX::Resize(*images[i].GetImage(0, 0, 0), width, height, DirectX::TEX_FILTER_LINEAR, resized)))
			Console::LogThrow("PBRテクスチャのサイズ変更に失敗しました");
		images[i] = std::move(resized);
	}

	DirectX::ScratchImage packed;
	if (FAILED(packed.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1)))
		Console::LogThrow("結合PBRテクスチャの確保に失敗しました");
	const auto sample = [&](size_t i, size_t x, size_t y, size_t channel, uint8_t fallback) {
		const auto* image = images[i].GetImage(0, 0, 0);

		return image ? image->pixels[y * image->rowPitch + x * 4 + channel] : fallback;
	};

	const auto* output = packed.GetImage(0, 0, 0);
	const auto roughness =
		static_cast<uint8_t>(std::clamp(material.parameters.Get<float>("PBR", "roughness", 0.0f), 0.0f, 1.0f) * 255.0f);
	const auto metalness =
		static_cast<uint8_t>(std::clamp(material.parameters.Get<float>("PBR", "metalness", 0.0f), 0.0f, 1.0f) * 255.0f);
	for (size_t y = 0; y < height; ++y)
		for (size_t x = 0; x < width; ++x)
		{
			auto* pixel = output->pixels + y * output->rowPitch + x * 4;
			pixel[0] = 255;
			pixel[1] = rough ? sample(2, x, y, 0, 255) : sample(0, x, y, 1, roughness);
			pixel[2] = metal ? sample(1, x, y, 0, 0) : sample(0, x, y, 2, metalness);
			pixel[3] = 255;
		}
	DirectX::Blob blob;
	if (FAILED(DirectX::SaveToDDSMemory(*output, DirectX::DDS_FLAGS_NONE, blob)))
		Console::LogThrow("結合PBRテクスチャのエンコードに失敗しました");
	const auto* begin = static_cast<const uint8_t*>(blob.GetBufferPointer());

	return {begin, begin + blob.GetBufferSize()};
}

void VMDLModel::BuildMaterialEmbeddedDDS(
	ID3D11Device* device, const std::filesystem::path& dirpath, VMDLModel::Material& material)
{
	BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("baseMap").fileName,
		material.parameters.GetTexture("baseMap").view.Get(), material.parameters.GetTexture("baseMap").dds);

	BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("normalMap").fileName,
		material.parameters.GetTexture("normalMap").view.Get(), material.parameters.GetTexture("normalMap").dds);

	BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("emissiveMap").fileName,
		material.parameters.GetTexture("emissiveMap").view.Get(), material.parameters.GetTexture("emissiveMap").dds);

	BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("occlusionMap").fileName,
		material.parameters.GetTexture("occlusionMap").view.Get(), material.parameters.GetTexture("occlusionMap").dds);

	SplitMetalnessRoughnessTexture(material);
	if (material.parameters.GetTexture("metalnessMap").dds.empty())
		BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("metalnessMap").fileName,
			material.parameters.GetTexture("metalnessMap").view.Get(),
			material.parameters.GetTexture("metalnessMap").dds);
	if (material.parameters.GetTexture("roughnessMap").dds.empty())
		BuildEmbeddedDDSFromFileOrSRV(device, dirpath, material.parameters.GetTexture("roughnessMap").fileName,
			material.parameters.GetTexture("roughnessMap").view.Get(),
			material.parameters.GetTexture("roughnessMap").dds);
}

void VMDLModel::CreateSRVFromEmbeddedDDSOrFile(ID3D11Device* device, const std::filesystem::path& dirpath,
	const std::string& textureFileName, const std::vector<uint8_t>& embeddedDDS, uint32_t dummyColor,
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv)
{
	if (srv != nullptr)
	{
		return;
	}

	if (!embeddedDDS.empty())
	{
		srv = GPUMemoryManager::Instance()
				  .LoadTexture(device, embeddedDDS.data(), embeddedDDS.size())
				  ->Get_shaderResourceView();

		return;
	}

	if (textureFileName.empty())
	{
		srv = GPUMemoryManager::Instance().LoadTexture(device, dummyColor)->Get_shaderResourceView();

		return;
	}

	std::filesystem::path texturePath = dirpath / ResourcePath::Path(textureFileName);

	srv = GPUMemoryManager::Instance()
			  .LoadTexture(device, ResourcePath::Text(texturePath), true)
			  ->Get_shaderResourceView();
}

void VMDLModel::BuildMaterialTextureResources(
	ID3D11Device* device, const std::filesystem::path& dirpath, VMDLModel::Material& material)
{
	SplitMetalnessRoughnessTexture(material);

	const auto build = [&](const char* name, uint32_t fallback) {
		auto& texture = material.parameters.GetTexture(name);
		texture.assigned = texture.assigned || !texture.fileName.empty() || !texture.dds.empty();
		CreateSRVFromEmbeddedDDSOrFile(device, dirpath, texture.fileName, texture.dds, fallback, texture.view);
	};
	build("baseMap", 0xFFFFFFFF);
	build("normalMap", 0xFFFF7F7F);
	build("emissiveMap", 0xFF000000);
	build("occlusionMap", 0xFFFFFFFF);
	build("metalnessMap", 0xFFFFFFFF);
	build("roughnessMap", 0xFFFFFFFF);
	MaterialManager::Instance().InitializeMaterial(material);
	material.parameters.LoadTextures(device, dirpath);
}

void VMDLModel::SyncMaterialTextureToSource(size_t materialIndex, MaterialTextureSlot slot)
{
	if (materialIndex >= materials.size() || materialIndex >= sourceMaterials.size()) return;

	const Material& source = materials[materialIndex];
	Material& target = sourceMaterials[materialIndex];

	switch (slot)
	{
	case MaterialTextureSlot::BaseColor:
		target.parameters.GetTexture("baseMap").fileName = source.parameters.GetTexture("baseMap").fileName;
		target.parameters.GetTexture("baseMap").dds = source.parameters.GetTexture("baseMap").dds;
		break;
	case MaterialTextureSlot::Normal:
		target.parameters.GetTexture("normalMap").fileName = source.parameters.GetTexture("normalMap").fileName;
		target.parameters.GetTexture("normalMap").dds = source.parameters.GetTexture("normalMap").dds;
		break;
	case MaterialTextureSlot::Metalness:
		target.parameters.GetTexture("metalnessMap").fileName = source.parameters.GetTexture("metalnessMap").fileName;
		target.parameters.GetTexture("metalnessMap").dds = source.parameters.GetTexture("metalnessMap").dds;
		break;
	case MaterialTextureSlot::Roughness:
		target.parameters.GetTexture("roughnessMap").fileName = source.parameters.GetTexture("roughnessMap").fileName;
		target.parameters.GetTexture("roughnessMap").dds = source.parameters.GetTexture("roughnessMap").dds;
		break;
	case MaterialTextureSlot::Occlusion:
		target.parameters.GetTexture("occlusionMap").fileName = source.parameters.GetTexture("occlusionMap").fileName;
		target.parameters.GetTexture("occlusionMap").dds = source.parameters.GetTexture("occlusionMap").dds;
		break;
	case MaterialTextureSlot::Emissive:
		target.parameters.GetTexture("emissiveMap").fileName = source.parameters.GetTexture("emissiveMap").fileName;
		target.parameters.GetTexture("emissiveMap").dds = source.parameters.GetTexture("emissiveMap").dds;
		break;
	}
}

bool VMDLModel::ReplaceMaterialTexture(
	size_t materialIndex, MaterialTextureSlot slot, const std::filesystem::path& texturePath)
{
	if (materialIndex >= materials.size() || texturePath.empty()) return false;

	Material& material = materials[materialIndex];
	std::string* filename = nullptr;
	std::vector<uint8_t>* embeddedDDS = nullptr;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>* srv = nullptr;

	bool* hasTexture = nullptr;

	switch (slot)
	{
	case MaterialTextureSlot::BaseColor:
		filename = &material.parameters.GetTexture("baseMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("baseMap").dds;
		srv = &material.parameters.GetTexture("baseMap").view;
		hasTexture = &material.parameters.GetTexture("baseMap").assigned;
		break;
	case MaterialTextureSlot::Normal:
		filename = &material.parameters.GetTexture("normalMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("normalMap").dds;
		srv = &material.parameters.GetTexture("normalMap").view;
		hasTexture = &material.parameters.GetTexture("normalMap").assigned;
		break;
	case MaterialTextureSlot::Metalness:
		filename = &material.parameters.GetTexture("metalnessMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("metalnessMap").dds;
		srv = &material.parameters.GetTexture("metalnessMap").view;
		hasTexture = &material.parameters.GetTexture("metalnessMap").assigned;
		break;
	case MaterialTextureSlot::Roughness:
		filename = &material.parameters.GetTexture("roughnessMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("roughnessMap").dds;
		srv = &material.parameters.GetTexture("roughnessMap").view;
		hasTexture = &material.parameters.GetTexture("roughnessMap").assigned;
		break;
	case MaterialTextureSlot::Occlusion:
		filename = &material.parameters.GetTexture("occlusionMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("occlusionMap").dds;
		srv = &material.parameters.GetTexture("occlusionMap").view;
		hasTexture = &material.parameters.GetTexture("occlusionMap").assigned;
		break;
	case MaterialTextureSlot::Emissive:
		filename = &material.parameters.GetTexture("emissiveMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("emissiveMap").dds;
		srv = &material.parameters.GetTexture("emissiveMap").view;
		hasTexture = &material.parameters.GetTexture("emissiveMap").assigned;
		break;
	}
	if (!filename || !embeddedDDS || !srv || !hasTexture) return false;

	try
	{
		auto* device = Game::Graphics::Instance().GetDevice();
		Texture texture(device, ResourcePath::Text(texturePath).c_str());
		std::vector<uint8_t> convertedDDS;
		if (FAILED(ConvertSRVToDDSBytes(device, texture.Get_shaderResourceView().Get(), convertedDDS))) return false;

		*filename = ResourcePath::Text(texturePath.filename());
		*embeddedDDS = std::move(convertedDDS);
		*srv = texture.Get_shaderResourceView();
		*hasTexture = true;
		SyncMaterialTextureToSource(materialIndex, slot);

		return true;
	}
	catch (const std::exception&)
	{
		return false;
	}
}

bool VMDLModel::ExportMaterialTexture(
	size_t materialIndex, MaterialTextureSlot slot, const std::filesystem::path& savePath)
{
	if (materialIndex >= materials.size() || savePath.empty()) return false;

	std::filesystem::path ext = savePath.extension();
	if (ext != ".dds" && ext != ".png")
	{
		return false;
	}

	Material& material = materials[materialIndex];
	std::vector<uint8_t>* embeddedDDS = nullptr;

	switch (slot)
	{
	case MaterialTextureSlot::BaseColor:
		embeddedDDS = &material.parameters.GetTexture("baseMap").dds;
		break;
	case MaterialTextureSlot::Normal:
		embeddedDDS = &material.parameters.GetTexture("normalMap").dds;
		break;
	case MaterialTextureSlot::Metalness:
		embeddedDDS = &material.parameters.GetTexture("metalnessMap").dds;
		break;
	case MaterialTextureSlot::Roughness:
		embeddedDDS = &material.parameters.GetTexture("roughnessMap").dds;
		break;
	case MaterialTextureSlot::Occlusion:
		embeddedDDS = &material.parameters.GetTexture("occlusionMap").dds;
		break;
	case MaterialTextureSlot::Emissive:
		embeddedDDS = &material.parameters.GetTexture("emissiveMap").dds;
		break;
	}

	if (!embeddedDDS) return false;

	try
	{
		ResourceManager::Instance().SaveResourceFile(savePath, [&](const std::filesystem::path& destination) {
			if (ext == ".dds")
			{
				std::ofstream file(destination, std::ios::binary | std::ios::trunc);
				file.write(reinterpret_cast<const char*>(embeddedDDS->data()),
					static_cast<std::streamsize>(embeddedDDS->size()));
				file.close();
				if (!file) Console::LogThrow("マテリアルテクスチャの書き込みに失敗しました");
			}
			else if (FAILED(SaveDDSAsPNG(*embeddedDDS, destination)))
				Console::LogThrow("マテリアルPNGの書き込みに失敗しました");
		});

		return true;
	}
	catch (const std::exception&)
	{
		return false;
	}
}

bool VMDLModel::ClearMaterialTexture(size_t materialIndex, MaterialTextureSlot slot)
{
	if (materialIndex >= materials.size()) return false;

	Material& material = materials[materialIndex];
	std::string* filename = nullptr;
	std::vector<uint8_t>* embeddedDDS = nullptr;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>* srv = nullptr;

	bool* hasTexture = nullptr;
	uint32_t dummyColor = 0xFFFFFFFF;

	switch (slot)
	{
	case MaterialTextureSlot::BaseColor:
		filename = &material.parameters.GetTexture("baseMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("baseMap").dds;
		srv = &material.parameters.GetTexture("baseMap").view;
		hasTexture = &material.parameters.GetTexture("baseMap").assigned;
		break;
	case MaterialTextureSlot::Normal:
		filename = &material.parameters.GetTexture("normalMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("normalMap").dds;
		srv = &material.parameters.GetTexture("normalMap").view;
		hasTexture = &material.parameters.GetTexture("normalMap").assigned;
		dummyColor = 0xFFFF7F7F;
		break;
	case MaterialTextureSlot::Metalness:
		filename = &material.parameters.GetTexture("metalnessMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("metalnessMap").dds;
		srv = &material.parameters.GetTexture("metalnessMap").view;
		hasTexture = &material.parameters.GetTexture("metalnessMap").assigned;
		break;
	case MaterialTextureSlot::Roughness:
		filename = &material.parameters.GetTexture("roughnessMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("roughnessMap").dds;
		srv = &material.parameters.GetTexture("roughnessMap").view;
		hasTexture = &material.parameters.GetTexture("roughnessMap").assigned;
		break;
	case MaterialTextureSlot::Occlusion:
		filename = &material.parameters.GetTexture("occlusionMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("occlusionMap").dds;
		srv = &material.parameters.GetTexture("occlusionMap").view;
		hasTexture = &material.parameters.GetTexture("occlusionMap").assigned;
		break;
	case MaterialTextureSlot::Emissive:
		filename = &material.parameters.GetTexture("emissiveMap").fileName;
		embeddedDDS = &material.parameters.GetTexture("emissiveMap").dds;
		srv = &material.parameters.GetTexture("emissiveMap").view;
		hasTexture = &material.parameters.GetTexture("emissiveMap").assigned;
		dummyColor = 0xFF000000;
		break;
	}
	if (!filename || !embeddedDDS || !srv || !hasTexture) return false;

	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> replacement;
	try
	{
		replacement = Texture(Game::Graphics::Instance().GetDevice(), dummyColor).Get_shaderResourceView();
	}
	catch (const std::exception&)
	{
		return false;
	}

	filename->clear();
	embeddedDDS->clear();
	*srv = std::move(replacement);
	*hasTexture = false;
	SyncMaterialTextureToSource(materialIndex, slot);

	return true;
}

bool VMDLModel::ResetMaterialToGLB(size_t materialIndex)
{
	if (materialIndex >= materials.size()) return false;

	const Material* glbMaterial = nullptr;

	for (const Material& source : sourceMaterials)
	{
		if (source.name != materials[materialIndex].name) continue;

		glbMaterial = &source;
		break;
	}
	if (!glbMaterial) return false;

	Material& material = materials[materialIndex];
	material.parameters.Get<Color>("PBR", "baseColor", Color(1, 1, 1, 1)) =
		glbMaterial->parameters.Get<Color>("PBR", "baseColor", Color(1, 1, 1, 1));
	material.parameters.Get<Color>("PBR", "emissiveColor", Color(0, 0, 0, 1)) =
		glbMaterial->parameters.Get<Color>("PBR", "emissiveColor", Color(0, 0, 0, 1));
	material.parameters.Get<float>("PBR", "metalness", 0.0f) =
		glbMaterial->parameters.Get<float>("PBR", "metalness", 0.0f);
	material.parameters.Get<float>("PBR", "roughness", 0.0f) =
		glbMaterial->parameters.Get<float>("PBR", "roughness", 0.0f);
	material.parameters.Get<float>("PBR", "occlusion", 1.0f) =
		glbMaterial->parameters.Get<float>("PBR", "occlusion", 1.0f);
	material.parameters.Get<float>("PBR", "occlusionStrength", 0.0f) =
		glbMaterial->parameters.Get<float>("PBR", "occlusionStrength", 0.0f);
	material.parameters.Get<float>("PBR", "shadowStrength", 1.0f) =
		glbMaterial->parameters.Get<float>("PBR", "shadowStrength", 1.0f);
	material.alphaCutoff = glbMaterial->alphaCutoff;
	material.alphaMode = glbMaterial->alphaMode;
	material.parameters.Get<Color>("PBR", "fresnelColor", Color(1, 1, 1, 0)) =
		glbMaterial->parameters.Get<Color>("PBR", "fresnelColor", Color(1, 1, 1, 0));
	material.parameters.Get<float>("PBR", "fresnelPower", 0.0f) =
		glbMaterial->parameters.Get<float>("PBR", "fresnelPower", 0.0f);
	material.parameters.Get<float>("PBR", "fresnelStrength", 0.0f) =
		glbMaterial->parameters.Get<float>("PBR", "fresnelStrength", 0.0f);
	material.parameters.Get<int>("PBR", "isFlatShading", 0) =
		glbMaterial->parameters.Get<int>("PBR", "isFlatShading", 0);

	return true;
}

VMDLModel::VMDLModel(
	const char* filename, float sampleRate, const char* savePath, const uint8_t* embeddedVmdl, size_t embeddedSize)
{
	auto device = Game::Graphics::Instance().GetDevice();

	std::filesystem::path sourceFilepath = ResourcePath::Path(filename);
	std::filesystem::path dirpath(sourceFilepath.parent_path());
	std::filesystem::path extension = sourceFilepath.extension();

	std::filesystem::path cerealFilepath;
	if (savePath && savePath[0] != '\0')
	{
		cerealFilepath = ResourcePath::Path(savePath);
	}
	else if (extension == ".vmdl")
	{
		cerealFilepath = sourceFilepath;
	}

	modelCacheFilepath = cerealFilepath;

	if (embeddedVmdl)
	{
		if (!embeddedSize || extension != ".vmdl") Console::LogThrow("埋め込みVMDLリソースが不正です");
		modelCacheFilepath.clear();
		std::istringstream stream(
			std::string(reinterpret_cast<const char*>(embeddedVmdl), embeddedSize), std::ios::binary | std::ios::in);
		Deserialize(stream);
	}
	else if (extension == ".vmdl" && std::filesystem::exists(sourceFilepath))
	{
		Deserialize(ResourcePath::Text(sourceFilepath).c_str());
	}
	else if (extension == ".gltf" || extension == ".glb")
	{
		GLTFImporter importer(filename);

		importer.LoadMaterials(materials, device);

		importer.LoadNodes(nodes);

		importer.LoadMeshes(meshes, nodes);

		importer.LoadAnimations(animations, nodes, sampleRate);

		for (Material& material : materials)
		{
			BuildMaterialEmbeddedDDS(device, dirpath, material);
		}

		sourceMaterials = materials;
	}
	else
	{
		Console::LogThrow("モデルファイルが存在しないか非対応です: " + ResourcePath::Text(sourceFilepath));
	}

	if (extension == ".gltf" || extension == ".glb") ApplyForwardDirectionCorrection();

	for (size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		const int parentIndex = nodes[nodeIndex].parentIndex;
		if (parentIndex >= static_cast<int>(nodes.size()))
			Console::LogThrow(
				"親ノード番号が不正です: ノード=" + std::to_string(nodeIndex) + ", 親=" + std::to_string(parentIndex));
	}

	for (size_t meshIndex = 0; meshIndex < meshes.size(); ++meshIndex)
	{
		Mesh& mesh = meshes[meshIndex];
		if (const ExternalMeshGroup* group = GetExternalMeshGroupForMesh(static_cast<int>(meshIndex)))
		{
			const auto found =
				std::find(group->meshIndices.begin(), group->meshIndices.end(), static_cast<int>(meshIndex));
			const size_t slot = static_cast<size_t>(found - group->meshIndices.begin());
			mesh.isDraw = slot < group->initialVisibility.size() && group->initialVisibility[slot] != 0;
		}
		if (mesh.materialIndex < 0 || mesh.materialIndex >= static_cast<int>(materials.size()))
			Console::LogThrow("マテリアル番号が不正です");
		if (mesh.nodeIndex < 0 || mesh.nodeIndex >= static_cast<int>(nodes.size()))
			Console::LogThrow("メッシュのノード番号が不正です");
		for (size_t boneIndex = 0; boneIndex < mesh.bones.size(); ++boneIndex)
		{
			const int nodeIndex = mesh.bones[boneIndex].nodeIndex;
			if (nodeIndex < 0 || nodeIndex >= static_cast<int>(nodes.size()))
				Console::LogThrow("ボーンのノード番号が不正です");
		}
	}

	for (Material& material : materials)
	{
		BuildMaterialTextureResources(device, dirpath, material);
	}

	for (size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		Node& node = nodes.at(nodeIndex);

		node.parent = node.parentIndex >= 0 ? &nodes.at(node.parentIndex) : nullptr;

		if (node.parent != nullptr)
		{
			node.parent->children.emplace_back(&node);
		}
	}

	for (Mesh& mesh : meshes)
	{
		mesh.material = &materials.at(mesh.materialIndex);

		mesh.node = &nodes.at(mesh.nodeIndex);

		const int meshIndex = static_cast<int>(&mesh - meshes.data());
		if (IsExternalMesh(meshIndex))
		{
			mesh.vertices.clear();
			mesh.indices.clear();
			mesh.geometry.reset();
			mesh.indexCount = 0;

			for (Bone& bone : mesh.bones) bone.node = &nodes.at(bone.nodeIndex);
			continue;
		}

		mesh.geometry = GPUMemoryManager::Instance().CreateMeshGeometry(device, mesh.vertices.data(),
			static_cast<UINT>(sizeof(Vertex) * mesh.vertices.size()), mesh.indices.data(),
			static_cast<UINT>(sizeof(uint32_t) * mesh.indices.size()));
		mesh.indexCount = static_cast<uint32_t>(mesh.indices.size());

		for (Bone& bone : mesh.bones)
		{
			bone.node = &nodes.at(bone.nodeIndex);
		}
	}

	UpdateTransform(Matrix::Identity);
	CaptureRuntimeMorphVisibility();

	// 読込完了後にVMDLを保存
	if (savePath && savePath[0] != '\0' && (extension == ".gltf" || extension == ".glb"))
	{
		Serialize(ResourcePath::Text(cerealFilepath).c_str());
	}
}

VMDLModel::VMDLModel(const VMDLModel& other)
	: materials(other.materials), sourceMaterials(other.sourceMaterials), meshes(other.meshes), nodes(other.nodes),
	  animations(other.animations), vmdlExtensionData(other.vmdlExtensionData), vmdlIKSettings(other.vmdlIKSettings),
	  vmdlIKPoles(other.vmdlIKPoles), vmdlIKRaySettings(other.vmdlIKRaySettings),
	  vmdlMultiLegIKSettings(other.vmdlMultiLegIKSettings), vmdlAnimationEditorData(other.vmdlAnimationEditorData),
	  vmdlAnimationControlData(other.vmdlAnimationControlData), vmdlTrailData(other.vmdlTrailData),
	  vmdlParticleData(other.vmdlParticleData), vmdlSoundData(other.vmdlSoundData), vmdlLightData(other.vmdlLightData),
	  vmdlPresentationData(other.vmdlPresentationData), externalMeshGroups(other.externalMeshGroups),
	  modelScale(other.modelScale), worldTransform(other.worldTransform), modelCacheFilepath(other.modelCacheFilepath)
{
	serialDocument = other.serialDocument;
	RebuildRuntimeReferences();
}

VMDLModel::VMDLModel(VMDLModel&& other) noexcept
	: materials(std::move(other.materials)), sourceMaterials(std::move(other.sourceMaterials)),
	  meshes(std::move(other.meshes)), nodes(std::move(other.nodes)), animations(std::move(other.animations)),
	  vmdlExtensionData(std::move(other.vmdlExtensionData)), vmdlIKSettings(std::move(other.vmdlIKSettings)),
	  vmdlIKPoles(std::move(other.vmdlIKPoles)), vmdlIKRaySettings(std::move(other.vmdlIKRaySettings)),
	  vmdlMultiLegIKSettings(std::move(other.vmdlMultiLegIKSettings)),
	  vmdlAnimationEditorData(std::move(other.vmdlAnimationEditorData)),
	  vmdlAnimationControlData(std::move(other.vmdlAnimationControlData)),
	  vmdlTrailData(std::move(other.vmdlTrailData)), vmdlParticleData(std::move(other.vmdlParticleData)),
	  vmdlSoundData(std::move(other.vmdlSoundData)), vmdlLightData(std::move(other.vmdlLightData)),
	  vmdlPresentationData(std::move(other.vmdlPresentationData)),
	  externalMeshGroups(std::move(other.externalMeshGroups)), modelScale(other.modelScale),
	  worldTransform(other.worldTransform), modelCacheFilepath(std::move(other.modelCacheFilepath))
{
	serialDocument = std::move(other.serialDocument);
	RebuildRuntimeReferences();
}

VMDLModel& VMDLModel::operator=(const VMDLModel& other)
{
	if (this == &other) return *this;

	serialDocument = other.serialDocument;

	materials = other.materials;
	sourceMaterials = other.sourceMaterials;
	meshes = other.meshes;
	nodes = other.nodes;
	animations = other.animations;
	vmdlExtensionData = other.vmdlExtensionData;
	vmdlIKSettings = other.vmdlIKSettings;
	vmdlIKPoles = other.vmdlIKPoles;
	vmdlIKRaySettings = other.vmdlIKRaySettings;
	vmdlMultiLegIKSettings = other.vmdlMultiLegIKSettings;
	vmdlAnimationEditorData = other.vmdlAnimationEditorData;
	vmdlAnimationControlData = other.vmdlAnimationControlData;
	materialAnimationTracks = other.materialAnimationTracks;
	vmdlTrailData = other.vmdlTrailData;
	vmdlParticleData = other.vmdlParticleData;
	vmdlSoundData = other.vmdlSoundData;
	vmdlLightData = other.vmdlLightData;
	vmdlPresentationData = other.vmdlPresentationData;
	externalMeshGroups = other.externalMeshGroups;
	modelScale = other.modelScale;
	worldTransform = other.worldTransform;
	modelCacheFilepath = other.modelCacheFilepath;
	RebuildRuntimeReferences();

	return *this;
}

VMDLModel& VMDLModel::operator=(VMDLModel&& other) noexcept
{
	if (this == &other) return *this;

	serialDocument = std::move(other.serialDocument);

	materials = std::move(other.materials);
	sourceMaterials = std::move(other.sourceMaterials);
	meshes = std::move(other.meshes);
	nodes = std::move(other.nodes);
	animations = std::move(other.animations);
	vmdlExtensionData = std::move(other.vmdlExtensionData);
	vmdlIKSettings = std::move(other.vmdlIKSettings);
	vmdlIKPoles = std::move(other.vmdlIKPoles);
	vmdlIKRaySettings = std::move(other.vmdlIKRaySettings);
	vmdlMultiLegIKSettings = std::move(other.vmdlMultiLegIKSettings);
	vmdlAnimationEditorData = std::move(other.vmdlAnimationEditorData);
	vmdlAnimationControlData = std::move(other.vmdlAnimationControlData);
	materialAnimationTracks = std::move(other.materialAnimationTracks);
	vmdlTrailData = std::move(other.vmdlTrailData);
	vmdlParticleData = std::move(other.vmdlParticleData);
	vmdlSoundData = std::move(other.vmdlSoundData);
	vmdlLightData = std::move(other.vmdlLightData);
	vmdlPresentationData = std::move(other.vmdlPresentationData);
	externalMeshGroups = std::move(other.externalMeshGroups);
	modelScale = other.modelScale;
	worldTransform = other.worldTransform;
	modelCacheFilepath = std::move(other.modelCacheFilepath);
	RebuildRuntimeReferences();

	return *this;
}

void VMDLModel::RebuildRuntimeReferences()
{
	for (Node& node : nodes)
	{
		node.parent = nullptr;
		node.children.clear();
	}

	for (Node& node : nodes)
	{
		if (node.parentIndex < 0) continue;
		if (node.parentIndex >= static_cast<int>(nodes.size())) continue;

		node.parent = &nodes[node.parentIndex];
		node.parent->children.emplace_back(&node);
	}

	for (Mesh& mesh : meshes)
	{
		mesh.material = nullptr;
		mesh.node = nullptr;
		if (mesh.materialIndex >= 0 && mesh.materialIndex < static_cast<int>(materials.size()))
			mesh.material = &materials[mesh.materialIndex];
		if (mesh.nodeIndex >= 0 && mesh.nodeIndex < static_cast<int>(nodes.size())) mesh.node = &nodes[mesh.nodeIndex];

		for (Bone& bone : mesh.bones)
		{
			bone.node = nullptr;
			if (bone.nodeIndex >= 0 && bone.nodeIndex < static_cast<int>(nodes.size()))
				bone.node = &nodes[bone.nodeIndex];
		}
	}

	UpdateTransform(Matrix::Identity);
	CaptureRuntimeMorphVisibility();
}

std::shared_ptr<VMDLModel> VMDLModel::Clone() const
{
	return std::make_shared<VMDLModel>(*this);
}

// 指定メッシュを削除し、モーフとマテリアルの参照番号を詰め直す
bool VMDLModel::RemoveMeshes(const std::vector<int>& meshIndices)
{
	if (meshIndices.empty() || meshes.empty()) return false;

	std::vector<uint8_t> removeFlags(meshes.size(), 0);

	for (int meshIndex : meshIndices)
	{
		if (meshIndex < 0 || meshIndex >= static_cast<int>(meshes.size())) return false;

		removeFlags[meshIndex] = 1;
	}

	for (VmdlMorph& morph : vmdlExtensionData.morphs)
	{
		std::vector<uint8_t> visibility;
		visibility.reserve(morph.meshVisibility.size());

		for (size_t meshIndex = 0; meshIndex < meshes.size(); ++meshIndex)
		{
			if (removeFlags[meshIndex] != 0) continue;

			visibility.push_back(
				meshIndex < morph.meshVisibility.size() ? morph.meshVisibility[meshIndex] : static_cast<uint8_t>(2));
		}

		morph.meshVisibility = std::move(visibility);
	}

	std::vector<int> meshRemap(meshes.size(), -1);

	int nextMesh = 0;

	for (size_t index = 0; index < meshes.size(); ++index)
		if (!removeFlags[index]) meshRemap[index] = nextMesh++;
	for (auto& group : externalMeshGroups)
	{
		const size_t existingSlots = group.cacheMeshIndices.size();
		group.cacheMeshIndices.resize(group.meshIndices.size());

		for (size_t slot = existingSlots; slot < group.meshIndices.size(); ++slot)
			group.cacheMeshIndices[slot] = static_cast<int>(slot);
		for (int slot = static_cast<int>(group.meshIndices.size()) - 1; slot >= 0; --slot)
		{
			const int index = group.meshIndices[slot];
			if (index >= 0 && index < static_cast<int>(meshRemap.size()) && meshRemap[index] >= 0)
			{
				group.meshIndices[slot] = meshRemap[index];
				continue;
			}

			group.meshIndices.erase(group.meshIndices.begin() + slot);
			if (slot < static_cast<int>(group.initialVisibility.size()))
				group.initialVisibility.erase(group.initialVisibility.begin() + slot);
			if (slot < static_cast<int>(group.cacheMeshIndices.size()))
				group.cacheMeshIndices.erase(group.cacheMeshIndices.begin() + slot);
			if (slot < static_cast<int>(group.meshKeys.size())) group.meshKeys.erase(group.meshKeys.begin() + slot);
		}
	}

	std::erase_if(externalMeshGroups, [](const auto& group) { return group.meshIndices.empty(); });

	std::vector<Mesh> keptMeshes;
	keptMeshes.reserve(meshes.size());

	for (size_t meshIndex = 0; meshIndex < meshes.size(); ++meshIndex)
	{
		if (removeFlags[meshIndex] == 0) keptMeshes.push_back(std::move(meshes[meshIndex]));
	}

	meshes = std::move(keptMeshes);

	std::vector<uint8_t> usedMaterials(materials.size(), 0);

	for (const Mesh& mesh : meshes)
	{
		if (mesh.materialIndex >= 0 && mesh.materialIndex < static_cast<int>(usedMaterials.size()))
			usedMaterials[mesh.materialIndex] = 1;
	}

	std::vector<int> materialRemap(materials.size(), -1);
	std::vector<Material> keptMaterials;
	std::vector<Material> keptSourceMaterials;

	const bool hasSourceMaterials = !sourceMaterials.empty();
	keptMaterials.reserve(materials.size());
	keptSourceMaterials.reserve(sourceMaterials.size());

	for (size_t materialIndex = 0; materialIndex < materials.size(); ++materialIndex)
	{
		if (usedMaterials[materialIndex] == 0) continue;

		materialRemap[materialIndex] = static_cast<int>(keptMaterials.size());
		keptMaterials.push_back(std::move(materials[materialIndex]));
		if (hasSourceMaterials)
		{
			if (materialIndex < sourceMaterials.size())
				keptSourceMaterials.push_back(std::move(sourceMaterials[materialIndex]));
			else keptSourceMaterials.push_back(keptMaterials.back());
		}
	}

	materials = std::move(keptMaterials);
	if (hasSourceMaterials) sourceMaterials = std::move(keptSourceMaterials);
	for (Mesh& mesh : meshes) mesh.materialIndex = materialRemap[mesh.materialIndex];
	std::erase_if(materialAnimationTracks, [&](const auto& track) {
		return track.materialIndex < 0 || track.materialIndex >= static_cast<int>(materialRemap.size()) ||
			   materialRemap[track.materialIndex] < 0;
	});

	for (auto& track : materialAnimationTracks) track.materialIndex = materialRemap[track.materialIndex];

	RebuildRuntimeReferences();

	return true;
}

// 付加コンポーネントの削除後に、ノードとアニメーションの参照番号を詰め直す
bool VMDLModel::RemoveNodes(const std::vector<int>& nodeIndices)
{
	if (nodeIndices.empty()) return false;

	std::vector<int> remap(nodes.size());

	for (size_t index = 0; index < nodes.size(); ++index) remap[index] = static_cast<int>(index);
	for (int index : nodeIndices)
	{
		if (index < 0 || index >= static_cast<int>(nodes.size())) return false;

		remap[index] = -1;
	}

	for (size_t index = 0; index < nodes.size(); ++index)
		if (remap[index] >= 0 && nodes[index].parentIndex >= 0 && remap[nodes[index].parentIndex] < 0) return false;
	const auto validComponents = [&](const auto& values) {
		return std::all_of(values.begin(), values.end(), [&](const auto& value) {
			return value.nodeIndex < 0 ||
				   (value.nodeIndex < static_cast<int>(remap.size()) && remap[value.nodeIndex] >= 0);
		});
	};
	if (!validComponents(vmdlExtensionData.rigidBodies) || !validComponents(vmdlExtensionData.colliders) ||
		!validComponents(vmdlExtensionData.springs) || !validComponents(vmdlExtensionData.springColliders) ||
		!validComponents(vmdlTrailData.trails) || !validComponents(vmdlParticleData.emitters) ||
		!validComponents(vmdlSoundData.sources) || !validComponents(vmdlLightData.pointLights) ||
		!validComponents(vmdlPresentationData.cameraShakes) || !validComponents(vmdlPresentationData.radialBlurs))
		return false;
	std::vector<int> deletingMeshes;

	for (size_t index = 0; index < meshes.size(); ++index)
	{
		const auto& mesh = meshes[index];
		if (mesh.nodeIndex >= 0 && remap[mesh.nodeIndex] < 0)
		{
			deletingMeshes.push_back(static_cast<int>(index));
			continue;
		}

		for (const auto& bone : mesh.bones)
			if (bone.nodeIndex >= 0 && remap[bone.nodeIndex] < 0) return false;
	}
	if (!deletingMeshes.empty()) RemoveMeshes(deletingMeshes);

	int next = 0;

	for (int& index : remap)
		if (index >= 0) index = next++;
	for (auto& animation : animations)
	{
		for (int index = static_cast<int>(remap.size()) - 1; index >= 0; --index)
			if (remap[index] < 0 && index < static_cast<int>(animation.nodeAnims.size()))
				animation.nodeAnims.erase(animation.nodeAnims.begin() + index);
	}

	for (auto& mesh : meshes)
	{
		mesh.nodeIndex = remap[mesh.nodeIndex];

		for (auto& bone : mesh.bones) bone.nodeIndex = remap[bone.nodeIndex];
	}

	const auto remapComponents = [&](auto& values) {
		for (auto& value : values)
			if (value.nodeIndex >= 0) value.nodeIndex = remap[value.nodeIndex];
	};
	remapComponents(vmdlExtensionData.rigidBodies);
	remapComponents(vmdlExtensionData.colliders);
	remapComponents(vmdlExtensionData.springs);
	remapComponents(vmdlExtensionData.springColliders);
	remapComponents(vmdlTrailData.trails);
	remapComponents(vmdlParticleData.emitters);
	remapComponents(vmdlSoundData.sources);
	remapComponents(vmdlLightData.pointLights);
	remapComponents(vmdlPresentationData.cameraShakes);
	remapComponents(vmdlPresentationData.radialBlurs);

	for (int index = static_cast<int>(nodes.size()) - 1; index >= 0; --index)
	{
		if (remap[index] < 0) nodes.erase(nodes.begin() + index);
		else if (nodes[index].parentIndex >= 0) nodes[index].parentIndex = remap[nodes[index].parentIndex];
	}

	RebuildRuntimeReferences();

	return true;
}

bool VMDLModel::ExternalizeMeshes(
	const std::string& path, const std::vector<int>& meshIndices, int activationMorphIndex)
{
	if (path.empty() || meshIndices.empty() || activationMorphIndex < -1 ||
		activationMorphIndex >= static_cast<int>(vmdlExtensionData.morphs.size()))
		return false;

	ExternalMeshGroup group;
	group.path = path;
	group.meshIndices = meshIndices;
	std::sort(group.meshIndices.begin(), group.meshIndices.end());
	group.meshIndices.erase(std::unique(group.meshIndices.begin(), group.meshIndices.end()), group.meshIndices.end());
	group.initialVisibility.assign(group.meshIndices.size(), 0);
	group.cacheMeshIndices.resize(group.meshIndices.size());
	std::iota(group.cacheMeshIndices.begin(), group.cacheMeshIndices.end(), 0);

	const auto bindingKeys = BuildMeshBindingKeys(meshes, nodes, materials);

	for (int meshIndex : group.meshIndices)
	{
		if (meshIndex < 0 || meshIndex >= static_cast<int>(meshes.size()) || IsExternalMesh(meshIndex)) return false;

		group.meshKeys.push_back(bindingKeys[meshIndex]);
	}

	std::vector<uint8_t>* activation = nullptr;
	if (activationMorphIndex >= 0)
	{
		activation = &vmdlExtensionData.morphs[activationMorphIndex].meshVisibility;
		activation->resize(meshes.size(), 2);
	}

	for (int meshIndex : group.meshIndices)
	{
		if (activation) (*activation)[meshIndex] = 1;
		Mesh& mesh = meshes[meshIndex];
		mesh.isDraw = false;
		mesh.vertices.clear();
		mesh.indices.clear();
		mesh.vertices.shrink_to_fit();
		mesh.indices.shrink_to_fit();
		mesh.geometry.reset();
		mesh.indexCount = 0;
	}

	externalMeshGroups.push_back(std::move(group));

	// 外部メッシュだけが使うテクスチャは VMSH 側に格納済みなので、VMDL との二重保持を避ける
	std::vector<uint8_t> candidateMaterials(materials.size(), 0);

	for (int meshIndex : meshIndices)
	{
		if (meshIndex < 0 || meshIndex >= static_cast<int>(meshes.size())) continue;

		const int materialIndex = meshes[meshIndex].materialIndex;
		if (materialIndex >= 0 && materialIndex < static_cast<int>(candidateMaterials.size()))
			candidateMaterials[materialIndex] = 1;
	}

	auto releaseTextures = [](Material& material) {
		material.parameters.GetTexture("baseMap").fileName.clear();
		material.parameters.GetTexture("normalMap").fileName.clear();
		material.parameters.GetTexture("emissiveMap").fileName.clear();
		material.parameters.GetTexture("occlusionMap").fileName.clear();
		material.parameters.GetTexture("metalnessRoughnessMap").fileName.clear();
		material.parameters.GetTexture("metalnessMap").fileName.clear();
		material.parameters.GetTexture("roughnessMap").fileName.clear();
		material.parameters.GetTexture("baseMap").dds.clear();
		material.parameters.GetTexture("normalMap").dds.clear();
		material.parameters.GetTexture("emissiveMap").dds.clear();
		material.parameters.GetTexture("occlusionMap").dds.clear();
		material.parameters.GetTexture("metalnessRoughnessMap").dds.clear();
		material.parameters.GetTexture("metalnessMap").dds.clear();
		material.parameters.GetTexture("roughnessMap").dds.clear();
		material.parameters.GetTexture("baseMap").dds.shrink_to_fit();
		material.parameters.GetTexture("normalMap").dds.shrink_to_fit();
		material.parameters.GetTexture("emissiveMap").dds.shrink_to_fit();
		material.parameters.GetTexture("occlusionMap").dds.shrink_to_fit();
		material.parameters.GetTexture("metalnessRoughnessMap").dds.shrink_to_fit();
		material.parameters.GetTexture("metalnessMap").dds.shrink_to_fit();
		material.parameters.GetTexture("roughnessMap").dds.shrink_to_fit();
		material.parameters.GetTexture("baseMap").view.Reset();
		material.parameters.GetTexture("normalMap").view.Reset();
		material.parameters.GetTexture("emissiveMap").view.Reset();
		material.parameters.GetTexture("occlusionMap").view.Reset();
		material.parameters.GetTexture("metalnessMap").view.Reset();
		material.parameters.GetTexture("roughnessMap").view.Reset();
	};

	for (int materialIndex = 0; materialIndex < static_cast<int>(candidateMaterials.size()); ++materialIndex)
	{
		if (candidateMaterials[materialIndex] == 0) continue;

		const bool usedByResidentMesh = std::any_of(meshes.begin(), meshes.end(), [&](const Mesh& mesh) {
			const int index = static_cast<int>(&mesh - meshes.data());

			return mesh.materialIndex == materialIndex && !IsExternalMesh(index);
		});
		if (usedByResidentMesh) continue;

		releaseTextures(materials[materialIndex]);
		if (materialIndex < static_cast<int>(sourceMaterials.size())) releaseTextures(sourceMaterials[materialIndex]);
	}

	CaptureRuntimeMorphVisibility();

	return true;
}

bool VMDLModel::RestoreExternalMeshes(int meshIndex, const std::filesystem::path& vmshPath, std::string* error)
{
	if (error) error->clear();
	int groupIndex = -1;

	for (int i = 0; i < static_cast<int>(externalMeshGroups.size()); ++i)
	{
		const auto& indices = externalMeshGroups[i].meshIndices;
		if (std::find(indices.begin(), indices.end(), meshIndex) == indices.end()) continue;

		groupIndex = i;
		break;
	}
	if (groupIndex < 0)
	{
		if (error) *error = "The selected mesh is not linked to a VMSH.";

		return false;
	}

	try
	{
		ExternalMeshGroup& group = externalMeshGroups[groupIndex];
		MeshCache cache(vmshPath, *this, {}, true);

		const auto found = std::find(group.meshIndices.begin(), group.meshIndices.end(), meshIndex);
		const size_t bindingSlot = static_cast<size_t>(found - group.meshIndices.begin());
		const int cacheSlot = bindingSlot < group.cacheMeshIndices.size() ? group.cacheMeshIndices[bindingSlot]
																		  : static_cast<int>(bindingSlot);
		if (cacheSlot < 0 || cacheSlot >= static_cast<int>(cache.meshes.size()))
			Console::LogThrow("選択したVMSHのメッシュ関連付けが不正です");

		const int targetMaterialIndex = meshes[meshIndex].materialIndex;
		Mesh restored = std::move(cache.meshes[cacheSlot]);
		if (restored.materialIndex < 0 || restored.materialIndex >= static_cast<int>(cache.materials.size()) ||
			targetMaterialIndex < 0 || targetMaterialIndex >= static_cast<int>(materials.size()))
			Console::LogThrow("VMSHのマテリアル関連付けが不正です");

		// 外部化中の常駐メッシュは遅延読み込みのため非表示になっている
		// 結合時はVMSHへ保存した元の表示状態を残しつつ、現在のモーフで
		// 表示中ならその状態も引き継ぐ
		const bool placeholderVisible = meshes[meshIndex].isDraw;
		const bool cachedVisible = restored.isDraw;
		Material restoredMaterial = cache.materials[restored.materialIndex];
		const Material& currentMaterial = materials[targetMaterialIndex];
		restoredMaterial.shaderId = currentMaterial.shaderId;
		restoredMaterial.shaderPath = currentMaterial.shaderPath;
		restoredMaterial.assetPath = currentMaterial.assetPath;
		restoredMaterial.shader = currentMaterial.shader;

		auto restoredParameters = currentMaterial.parameters;

		for (const auto& [name, value] : restoredMaterial.parameters.Get_values())
			if (const auto* texture = std::get_if<MaterialTexture>(&value)) restoredParameters.Set(name, *texture);
		restoredMaterial.parameters = std::move(restoredParameters);
		materials[targetMaterialIndex] = restoredMaterial;
		if (sourceMaterials.size() < materials.size()) sourceMaterials.resize(materials.size());
		sourceMaterials[targetMaterialIndex] = restoredMaterial;
		restored.materialIndex = targetMaterialIndex;
		restored.isDraw = cachedVisible || placeholderVisible;
		meshes[meshIndex] = std::move(restored);

		group.meshIndices.erase(group.meshIndices.begin() + bindingSlot);
		if (bindingSlot < group.initialVisibility.size())
			group.initialVisibility.erase(group.initialVisibility.begin() + bindingSlot);
		if (bindingSlot < group.cacheMeshIndices.size())
			group.cacheMeshIndices.erase(group.cacheMeshIndices.begin() + bindingSlot);
		if (bindingSlot < group.meshKeys.size()) group.meshKeys.erase(group.meshKeys.begin() + bindingSlot);
		if (group.meshIndices.empty()) externalMeshGroups.erase(externalMeshGroups.begin() + groupIndex);
		RebuildRuntimeReferences();
		CaptureRuntimeMorphVisibility();

		return true;
	}
	catch (const std::exception& exception)
	{
		if (error) *error = exception.what();

		return false;
	}
}

bool VMDLModel::SetExternalMeshPath(int meshIndex, const std::string& path)
{
	for (ExternalMeshGroup& group : externalMeshGroups)
	{
		if (std::find(group.meshIndices.begin(), group.meshIndices.end(), meshIndex) == group.meshIndices.end())
			continue;
		group.path = path;

		return true;
	}

	return false;
}

bool VMDLModel::IsExternalMesh(int meshIndex) const
{
	return GetExternalMeshGroupForMesh(meshIndex) != nullptr;
}

const VMDLModel::ExternalMeshGroup* VMDLModel::GetExternalMeshGroupForMesh(int meshIndex) const
{
	for (const ExternalMeshGroup& group : externalMeshGroups)
		if (std::find(group.meshIndices.begin(), group.meshIndices.end(), meshIndex) != group.meshIndices.end())
			return &group;
	return nullptr;
}

VMDLModel::VMDLModel(const VMDLModel& other, RenderPoseCloneTag)
	: nodes(other.nodes), modelScale(other.modelScale), worldTransform(other.worldTransform)
{
	serialDocument = other.serialDocument;
	materials.reserve(other.materials.size());

	for (const Material& source : other.materials)
	{
		Material& target = materials.emplace_back();
		target.name = source.name;
		target.shaderId = source.shaderId;
		target.shaderPath = source.shaderPath;
		target.assetPath = source.assetPath;
		target.shader = source.shader;
		target.parameters = GPUMemoryManager::Instance().CloneMaterialParameters(source.parameters);
		target.alphaCutoff = source.alphaCutoff;
		target.alphaMode = source.alphaMode;
	}

	meshes.reserve(other.meshes.size());

	for (const Mesh& source : other.meshes)
	{
		Mesh& target = meshes.emplace_back();
		target.bones = source.bones;
		target.nodeIndex = source.nodeIndex;
		target.materialIndex = source.materialIndex;
		target.isDraw = source.isDraw;
		target.indexCount = source.indexCount;
		target.geometry = source.geometry;
	}

	RebuildRuntimeReferences();
	UpdateTransform(other.worldTransform);
}

std::shared_ptr<VMDLModel> VMDLModel::CloneRuntimeInstance(bool includeGeometry) const
{
	PROFILE_FUNCTION();

	auto result = CloneRenderPose();
	if (includeGeometry)
	{
		for (size_t i = 0; i < meshes.size(); ++i)
		{
			result->meshes[i].vertices = meshes[i].vertices;
			result->meshes[i].indices = meshes[i].indices;
		}
	}

	result->animations = animations;
	result->vmdlExtensionData = vmdlExtensionData;
	result->vmdlIKSettings = vmdlIKSettings;
	result->vmdlIKPoles = vmdlIKPoles;
	result->vmdlIKRaySettings = vmdlIKRaySettings;
	result->vmdlMultiLegIKSettings = vmdlMultiLegIKSettings;
	result->vmdlAnimationEditorData = vmdlAnimationEditorData;
	result->vmdlAnimationControlData = vmdlAnimationControlData;
	result->materialAnimationTracks = materialAnimationTracks;
	result->vmdlTrailData = vmdlTrailData;
	result->vmdlParticleData = vmdlParticleData;
	result->vmdlSoundData = vmdlSoundData;
	result->vmdlLightData = vmdlLightData;
	result->vmdlPresentationData = vmdlPresentationData;
	result->externalMeshGroups = externalMeshGroups;
	result->modelCacheFilepath = modelCacheFilepath;
	result->RebuildRuntimeReferences();
	result->ApplyInitialMorphs();
	result->UpdateTransform(worldTransform);

	return result;
}

std::shared_ptr<VMDLModel> VMDLModel::CloneRenderPose() const
{
	return std::shared_ptr<VMDLModel>(new VMDLModel(*this, RenderPoseCloneTag{}));
}

std::shared_ptr<VMDLModel> VMDLModel::CloneRenderPose(const std::vector<std::shared_ptr<MeshCache>>& caches) const
{
	auto result = CloneRenderPose();

	for (const auto& cache : caches)
	{
		if (!cache) continue;

		const int materialOffset = static_cast<int>(result->materials.size());
		result->materials.insert(result->materials.end(), cache->materials.begin(), cache->materials.end());

		for (const Mesh& source : cache->meshes)
		{
			if (!source.isDraw || !source.geometry) continue;

			Mesh& target = result->meshes.emplace_back();
			target.bones = source.bones;
			target.nodeIndex = source.nodeIndex;
			target.materialIndex = materialOffset + source.materialIndex;
			target.isDraw = true;
			target.indexCount = source.indexCount;
			target.geometry = source.geometry;
		}
	}

	result->RebuildRuntimeReferences();
	result->UpdateTransform(worldTransform);

	return result;
}

bool VMDLModel::GetLocalBounds(Vector3& center, Vector3& size) const
{
	const float limit = std::numeric_limits<float>::max();
	Vector3 minimum(limit), maximum(-limit);

	bool found = false;
	const Matrix placement =
		Matrix::CreateScale(Get_modelScale()) * Matrix::CreateTranslation(Get_vmdlExtensionData().rootOffset);
	for (const auto& mesh : Get_meshes())
	{
		if (!mesh.isDraw) continue;

		const Matrix world = (mesh.node ? mesh.node->globalTransform : Matrix::Identity) * placement;

		for (const auto& vertex : mesh.vertices)
		{
			const Vector3 point = Vector3::Transform(vertex.position, world);
			minimum = Vector3::Min(minimum, point);
			maximum = Vector3::Max(maximum, point);
			found = true;
		}
	}
	if (!found) return false;

	center = (minimum + maximum) * 0.5f;
	size = maximum - minimum;

	return size.x > 0.0001f && size.y > 0.0001f && size.z > 0.0001f;
}

bool VMDLModel::HasSkeleton() const
{
	for (const Mesh& mesh : meshes)
		if (!mesh.bones.empty()) return true;

	return false;
}

void VMDLModel::AppendAnimations(const char* filename)
{
	std::filesystem::path filepath = ResourcePath::Path(filename);

	if (filepath.extension() == ".gltf" || filepath.extension() == ".glb")
	{
		GLTFImporter importer(filename);

		std::vector<Node> animNodes;
		importer.LoadNodes(animNodes);

		std::vector<Animation> newAnims;
		importer.LoadAnimations(newAnims, animNodes);

		std::unordered_map<std::string, int> modelNodeMap;

		for (int i = 0; i < (int)nodes.size(); ++i) modelNodeMap[nodes[i].name] = i;

		for (Animation& anim : newAnims)
		{
			Animation remapped;
			//remapped.name = anim.name;
			remapped.name = ResourcePath::Text(filepath.stem());
			remapped.secondsLength = anim.secondsLength;
			remapped.nodeAnims.resize(nodes.size());

			for (int i = 0; i < (int)nodes.size(); ++i)
			{
				VMDLModel::VectorKeyframe pk;
				pk.seconds = 0.0f;
				pk.value = nodes[i].position;
				remapped.nodeAnims[i].positionKeyframes.push_back(pk);
				pk.seconds = anim.secondsLength;
				remapped.nodeAnims[i].positionKeyframes.push_back(pk);

				VMDLModel::QuaternionKeyframe rk;
				rk.seconds = 0.0f;
				rk.value = nodes[i].rotation;
				remapped.nodeAnims[i].rotationKeyframes.push_back(rk);
				rk.seconds = anim.secondsLength;
				remapped.nodeAnims[i].rotationKeyframes.push_back(rk);

				VMDLModel::VectorKeyframe sk;
				sk.seconds = 0.0f;
				sk.value = nodes[i].scale;
				remapped.nodeAnims[i].scaleKeyframes.push_back(sk);
				sk.seconds = anim.secondsLength;
				remapped.nodeAnims[i].scaleKeyframes.push_back(sk);
			}

			for (int animIdx = 0; animIdx < (int)animNodes.size(); ++animIdx)
			{
				auto it = modelNodeMap.find(animNodes[animIdx].name);
				if (it != modelNodeMap.end())
				{
					remapped.nodeAnims[it->second] = anim.nodeAnims[animIdx];
				}
			}

			animations.push_back(std::move(remapped));
		}
	}
	else
	{
		Console::LogThrow("Model fileが見つかりません");
	}
}

int VMDLModel::GetAnimationIndex(const char* name) const
{
	for (size_t animationIndex = 0; animationIndex < animations.size(); ++animationIndex)
	{
		if (animations.at(animationIndex).name == name)
		{
			return static_cast<int>(animationIndex);
		}
	}

	const std::string message = "animationが見つかりません: " + std::string(name);
	Console::LogThrow(message);

	return -1;
}

static void UpdateNodeTransform(VMDLModel::Node& node, const Matrix& parentGlobal, const Matrix& worldTransform)
{
	Matrix S = Matrix::CreateScale(node.scale);
	Matrix R = Matrix::CreateFromQuaternion(node.rotation);
	Matrix T = Matrix::CreateTranslation(node.position);
	Matrix localTransform = S * R * T;
	Matrix globalTransform = localTransform * parentGlobal;

	node.localTransform = localTransform;
	node.globalTransform = globalTransform;
	node.worldTransform = globalTransform * worldTransform;

	for (VMDLModel::Node* child : node.children)
	{
		UpdateNodeTransform(*child, globalTransform, worldTransform);
	}
}

int VMDLModel::GetNodeIndex(const char* name) const
{
	if (!name) return -1;

	const char* separator = strchr(name, ':');
	if (separator && separator != name)
	{
		int referencedIndex = -1;
		const auto result = std::from_chars(name, separator, referencedIndex);
		if (result.ec == std::errc() && result.ptr == separator && referencedIndex >= 0 &&
			referencedIndex < static_cast<int>(nodes.size()) && nodes[referencedIndex].name == separator + 1)
		{
			return referencedIndex;
		}
	}

	for (size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		if (nodes.at(nodeIndex).name == name)
		{
			return static_cast<int>(nodeIndex);
		}
	}

	return -1;
}

int VMDLModel::GetMorphIndex(const char* name) const
{
	if (!name) return -1;

	const std::string normalizedName = ToUpperAscii(name);

	const auto& morphs = vmdlExtensionData.morphs;

	for (int i = 0; i < static_cast<int>(morphs.size()); ++i)
	{
		if (ToUpperAscii(morphs[i].name) == normalizedName) return i;
	}

	return -1;
}

void VMDLModel::NormalizeMorphNames()
{
	auto& morphs = vmdlExtensionData.morphs;
	std::vector<VmdlMorph> normalizedMorphs;
	normalizedMorphs.reserve(morphs.size());
	std::vector<int> indexMap(morphs.size(), -1);
	std::unordered_map<std::string, int> nameToIndex;

	for (int oldIndex = 0; oldIndex < static_cast<int>(morphs.size()); ++oldIndex)
	{
		VmdlMorph& morph = morphs[oldIndex];
		morph.name = ToUpperAscii(morph.name);
		if (morph.name.empty()) morph.name = "MORPH";

		const auto found = nameToIndex.find(morph.name);
		if (found != nameToIndex.end())
		{
			indexMap[oldIndex] = found->second;
			continue;
		}

		const int newIndex = static_cast<int>(normalizedMorphs.size());
		indexMap[oldIndex] = newIndex;
		nameToIndex.emplace(morph.name, newIndex);
		normalizedMorphs.push_back(std::move(morph));
	}

	for (auto& track : vmdlAnimationControlData.morphTracks)
	{
		for (auto& key : track.keys)
		{
			if (key.morphIndex < 0 || key.morphIndex >= static_cast<int>(indexMap.size()))
			{
				key.morphIndex = -1;
				continue;
			}

			key.morphIndex = indexMap[key.morphIndex];
		}

		std::erase_if(track.keys, [](const VmdlMorphKeyframe& key) { return key.morphIndex < 0; });
	}

	morphs = std::move(normalizedMorphs);
}

void VMDLModel::NormalizeAttachmentNames()
{
	for (VmdlRigidBody& rigidBody : vmdlExtensionData.rigidBodies)
	{
		rigidBody.name = ToUpperAscii(rigidBody.name);
		if (rigidBody.name.empty()) rigidBody.name = "RIGIDBODY";
	}

	for (VmdlCollider& collider : vmdlExtensionData.colliders)
	{
		collider.name = ToUpperAscii(collider.name);
		if (collider.name.empty()) collider.name = "COLLIDER";
	}

	for (VmdlSpring& spring : vmdlExtensionData.springs)
	{
		spring.name = ToUpperAscii(spring.name);
		if (spring.name.empty()) spring.name = "SPRING";
	}

	for (VmdlSpringCollider& springCollider : vmdlExtensionData.springColliders)
	{
		springCollider.name = ToUpperAscii(springCollider.name);
		if (springCollider.name.empty()) springCollider.name = "SPRING COLLIDER";
	}

	for (VmdlTrail& trail : vmdlTrailData.trails)
	{
		trail.name = ToUpperAscii(trail.name);
		if (trail.name.empty()) trail.name = "TRAIL";
	}

	for (VmdlParticleEmitter& emitter : vmdlParticleData.emitters)
	{
		emitter.name = ToUpperAscii(emitter.name);
		if (emitter.name.empty()) emitter.name = "PARTICLE";
	}

	for (VmdlSoundSource& source : vmdlSoundData.sources)
	{
		source.name = ToUpperAscii(source.name);
		if (source.name.empty()) source.name = "SOUND SOURCE";
	}

	for (VmdlPointLight& light : vmdlLightData.pointLights)
	{
		light.name = ToUpperAscii(light.name);
		if (light.name.empty()) light.name = "POINT LIGHT";
	}
}

bool VMDLModel::ApplyMorph(const char* name)
{
	return ApplyMorph(GetMorphIndex(name));
}

void VMDLModel::ApplyInitialMorphs()
{
	for (int i = 0; i < static_cast<int>(vmdlExtensionData.morphs.size()); ++i)
	{
		if (vmdlExtensionData.morphs[i].applyOnInitialize) ApplyMorph(i);
	}
}

bool VMDLModel::ApplyMorph(int morphIndex)
{
	const auto& morphs = vmdlExtensionData.morphs;
	if (morphIndex < 0 || morphIndex >= static_cast<int>(morphs.size())) return false;

	if (runtimeMorphVisibility.size() != meshes.size()) CaptureRuntimeMorphVisibility();

	const auto& visibility = morphs[morphIndex].meshVisibility;
	const size_t count = std::min(meshes.size(), visibility.size());

	for (size_t i = 0; i < count; ++i)
	{
		if (visibility[i] == 1) runtimeMorphVisibility[i] = 1;
		else if (visibility[i] == 0) runtimeMorphVisibility[i] = 0;
	}

	return ApplyMorphToMeshes(morphIndex);
}

void VMDLModel::UpdateTransform(const Matrix& worldTransform)
{
	PROFILE_FUNCTION();
	this->worldTransform = worldTransform;

	for (Node& node : nodes)
	{
		if (node.parent == nullptr)
		{
			UpdateNodeTransform(node, Matrix::Identity, worldTransform);
		}
	}
}

Matrix VMDLModel::GetRenderScaleTransform() const
{
	if (modelScale == 1.0f) return Matrix::Identity;

	const Vector3 pivot = worldTransform.Translation();

	return Matrix::CreateTranslation(-pivot) * Matrix::CreateScale(modelScale) * Matrix::CreateTranslation(pivot);
}

Matrix VMDLModel::GetScaledAttachmentTransform(const Matrix& unscaledWorldTransform) const
{
	return unscaledWorldTransform * GetRenderScaleTransform();
}

Vector3 VMDLModel::GetScaledAttachmentVector(const Vector3& unscaledValue) const
{
	return unscaledValue * modelScale;
}

Vector3 VMDLModel::GetUnscaledAttachmentVector(const Vector3& scaledValue) const
{
	return scaledValue / modelScale;
}

void VMDLModel::ComputeAnimation(int animationIndex, int nodeIndex, float time, NodePose& nodePose) const
{
	PROFILE_FUNCTION();
	const Animation& animation = animations.at(animationIndex);
	const NodeAnim& nodeAnim = animation.nodeAnims.at(nodeIndex);

	if (!nodeAnim.positionKeyframes.empty())
	{
		nodePose.position = nodeAnim.positionKeyframes.back().value;

		for (size_t index = 1; index < nodeAnim.positionKeyframes.size(); ++index)
		{
			const VectorKeyframe& previous = nodeAnim.positionKeyframes[index - 1];
			const VectorKeyframe& next = nodeAnim.positionKeyframes[index];
			if (time > next.seconds) continue;

			const float duration = next.seconds - previous.seconds;
			const float rate = duration > 0.00001f ? (time - previous.seconds) / duration : 0.0f;
			nodePose.position =
				time <= previous.seconds ? previous.value : Vector3::Lerp(previous.value, next.value, rate);
			break;
		}
	}
	if (!nodeAnim.rotationKeyframes.empty())
	{
		nodePose.rotation = nodeAnim.rotationKeyframes.back().value;

		for (size_t index = 1; index < nodeAnim.rotationKeyframes.size(); ++index)
		{
			const QuaternionKeyframe& previous = nodeAnim.rotationKeyframes[index - 1];
			const QuaternionKeyframe& next = nodeAnim.rotationKeyframes[index];
			if (time > next.seconds) continue;

			const float duration = next.seconds - previous.seconds;
			const float rate = duration > 0.00001f ? (time - previous.seconds) / duration : 0.0f;
			nodePose.rotation =
				time <= previous.seconds ? previous.value : Quaternion::Slerp(previous.value, next.value, rate);
			break;
		}
	}
	if (!nodeAnim.scaleKeyframes.empty())
	{
		nodePose.scale = nodeAnim.scaleKeyframes.back().value;

		for (size_t index = 1; index < nodeAnim.scaleKeyframes.size(); ++index)
		{
			const VectorKeyframe& previous = nodeAnim.scaleKeyframes[index - 1];
			const VectorKeyframe& next = nodeAnim.scaleKeyframes[index];
			if (time > next.seconds) continue;

			const float duration = next.seconds - previous.seconds;
			const float rate = duration > 0.00001f ? (time - previous.seconds) / duration : 0.0f;
			nodePose.scale =
				time <= previous.seconds ? previous.value : Vector3::Lerp(previous.value, next.value, rate);
			break;
		}
	}
}

void VMDLModel::ComputeAnimation(int animationIndex, float time, std::vector<NodePose>& nodePoses) const
{
	PROFILE_FUNCTION();
	if (nodePoses.size() != nodes.size())
	{
		nodePoses.resize(nodes.size());
	}

	for (size_t nodeIndex = 0; nodeIndex < nodePoses.size(); ++nodeIndex)
	{
		ComputeAnimation(animationIndex, static_cast<int>(nodeIndex), time, nodePoses.at(nodeIndex));
	}
}

void VMDLModel::ResetVmdlIKLegsForType()
{
	auto& settings = vmdlIKSettings;
	settings.legs.clear();
	vmdlIKPoles.clear();
	vmdlIKRaySettings.clear();

	int legCount = 0;
	if (settings.type == 1) legCount = 2;
	else if (settings.type == 2) legCount = 4;
	else if (settings.type == 3) legCount = 8;
	settings.legs.resize(legCount);
	vmdlIKPoles.resize(legCount);
	NormalizeVmdlIKRaySettings();

	constexpr const char* humanNames[] = {"Left", "Right"};
	constexpr const char* quadrupedNames[] = {"Front Left", "Front Right", "Back Left", "Back Right"};

	for (int i = 0; i < legCount; ++i)
	{
		if (settings.type == 1) settings.legs[i].name = humanNames[i];
		else if (settings.type == 2) settings.legs[i].name = quadrupedNames[i];
		else settings.legs[i].name = "Leg " + std::to_string(i + 1);
	}

	AutoAssignVmdlIKNodes();
}

void VMDLModel::NormalizeVmdlIKRaySettings()
{
	const size_t previousSize = vmdlIKRaySettings.size();
	vmdlIKRaySettings.resize(vmdlIKSettings.legs.size());

	const float defaultStartHeight = vmdlIKSettings.type == 1 ? 0.2f : 1.0f;
	const float defaultLength = vmdlIKSettings.type == 1 ? 0.7f : 6.0f;

	for (size_t index = 0; index < vmdlIKRaySettings.size(); ++index)
	{
		auto& ray = vmdlIKRaySettings[index];
		if (index >= previousSize)
		{
			ray.startOffset = Vector3(0.0f, defaultStartHeight, 0.0f);
			ray.length = defaultLength;
		}

		ray.length = std::max(0.01f, ray.length);
	}
}

bool VMDLModel::AutoAssignVmdlIKNodes()
{
	if (vmdlIKSettings.type == 0 || nodes.empty()) return false;

	bool changed = false;
	int centerIndex = -1;
	if (vmdlIKSettings.type == 1)
		centerIndex = FindBestIkNode(nodes, {"HIPS", "PELVIS", "WAIST", "HIP", "ROOT", "骨盤", "腰"}, 0, 0, -1);
	else if (vmdlIKSettings.type == 2)
		centerIndex =
			FindBestIkNode(nodes, {"BODY", "SPINE", "CHEST", "PELVIS", "HIPS", "ROOT", "胴体", "背骨"}, 0, 0, -1);
	else centerIndex = FindBestIkNode(nodes, {"THORAX", "BODY", "CHEST", "ROOT", "胸部", "胴体"}, 0, 0, -1);
	if (centerIndex >= 0) changed |= AssignIkNodeReference(vmdlIKSettings.centerNode, nodes, centerIndex);
	else centerIndex = GetNodeIndex(vmdlIKSettings.centerNode.c_str());

	for (int i = 0; i < static_cast<int>(vmdlIKSettings.legs.size()); ++i)
	{
		auto& leg = vmdlIKSettings.legs[i];
		const int side = i % 2 == 0 ? -1 : 1;
		const int region = vmdlIKSettings.type == 2 ? (i < 2 ? -1 : 1) : 0;
		const int legNumber = vmdlIKSettings.type == 3 ? i + 1 : 0;

		int rootIndex = -1;
		int midIndex = -1;
		int tipIndex = -1;
		int contactIndex = -1;
		if (vmdlIKSettings.type == 1)
		{
			rootIndex =
				FindBestIkNode(nodes, {"UPPERLEG", "UPLEG", "THIGH", "太もも", "腿", "足"}, side, 0, centerIndex);
			midIndex =
				FindBestIkNode(nodes, {"LOWERLEG", "CALF", "SHIN", "KNEE", "ひざ", "膝", "すね"}, side, 0, rootIndex);
			tipIndex = FindBestIkNode(nodes, {"FOOT", "ANKLE", "足首", "足"}, side, 0, midIndex);
			contactIndex = FindBestIkNode(nodes, {"TOEBASE", "TOE", "BALL", "つま先", "爪先"}, side, 0, tipIndex);
		}
		else if (vmdlIKSettings.type == 2)
		{
			if (region < 0)
			{
				rootIndex = FindBestIkNode(
					nodes, {"UPPERARM", "SHOULDER", "FRONTLEG", "FORELEG", "ARM", "LEG"}, side, region, centerIndex);
				midIndex = FindBestIkNode(
					nodes, {"LOWERARM", "FOREARM", "ELBOW", "LOWERLEG", "KNEE"}, side, region, rootIndex);
				tipIndex = FindBestIkNode(nodes, {"HAND", "FRONTFOOT", "PAW", "FOOT", "WRIST"}, side, region, midIndex);
			}
			else
			{
				rootIndex = FindBestIkNode(
					nodes, {"UPPERLEG", "THIGH", "HINDLEG", "BACKLEG", "LEG"}, side, region, centerIndex);
				midIndex = FindBestIkNode(nodes, {"LOWERLEG", "CALF", "SHIN", "KNEE"}, side, region, rootIndex);
				tipIndex = FindBestIkNode(nodes, {"FOOT", "PAW", "ANKLE", "HOOF"}, side, region, midIndex);
			}

			contactIndex = FindBestIkNode(nodes, {"TOE", "CLAW", "HOOF", "BALL"}, side, region, tipIndex);
		}
		else
		{
			rootIndex = FindBestIkNode(nodes, {"COXA", "LEGROOT", "LEG"}, 0, 0, centerIndex, legNumber);
			midIndex = FindBestIkNode(nodes, {"FEMUR", "LEGMID", "LEG"}, 0, 0, rootIndex, legNumber);
			tipIndex = FindBestIkNode(nodes, {"TIBIA", "LEGTIP", "LEG"}, 0, 0, midIndex, legNumber);
			contactIndex = FindBestIkNode(nodes, {"TARSUS", "FOOT", "TOE"}, 0, 0, tipIndex, legNumber);
		}

		changed |= AssignIkNodeReference(leg.root, nodes, rootIndex);
		changed |= AssignIkNodeReference(leg.mid, nodes, midIndex);
		changed |= AssignIkNodeReference(leg.tip, nodes, tipIndex);
		changed |= AssignIkNodeReference(leg.contact, nodes, contactIndex);
	}

	return changed;
}

VMDLModel::VmdlIkContactOffsetTrack* VMDLModel::FindIkContactOffsetTrack(const std::string& animationName)
{
	for (auto& track : vmdlAnimationEditorData.ikContactOffsetTracks)
		if (track.animationName == animationName) return &track;
	return nullptr;
}

VMDLModel::VmdlIkContactOffsetTrack& VMDLModel::GetOrCreateIkContactOffsetTrack(const std::string& animationName)
{
	if (auto* track = FindIkContactOffsetTrack(animationName)) return *track;

	auto& track = vmdlAnimationEditorData.ikContactOffsetTracks.emplace_back();
	track.animationName = animationName;

	return track;
}

float VMDLModel::EvaluateIkContactOffset(int animationIndex, float time) const
{
	const float defaultOffset = vmdlMultiLegIKSettings.contactOffset;
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return defaultOffset;

	for (const auto& track : vmdlAnimationEditorData.ikContactOffsetTracks)
	{
		if (track.animationName != animations[animationIndex].name || track.keys.empty()) continue;
		if (time <= track.keys.front().seconds) return track.keys.front().contactOffset;

		for (size_t i = 1; i < track.keys.size(); ++i)
		{
			const auto& left = track.keys[i - 1];
			const auto& right = track.keys[i];
			if (time > right.seconds) continue;

			const float duration = right.seconds - left.seconds;
			if (duration <= 0.00001f) return right.contactOffset;

			const float progress = std::clamp((time - left.seconds) / duration, 0.0f, 1.0f);
			const float smoothProgress = progress * progress * (3.0f - 2.0f * progress);

			return std::lerp(left.contactOffset, right.contactOffset, smoothProgress);
		}

		return track.keys.back().contactOffset;
	}

	return defaultOffset;
}

float VMDLModel::EvaluateFootIKWeight(int animationIndex, float time, int footIndex) const
{
	if (animationIndex < 0) return 0.0f;

	if (animationIndex >= static_cast<int>(animations.size())) return 0.0f;

	const Animation& animation = animations[animationIndex];
	if (animation.secondsLength > 0.0f)
	{
		while (time < 0.0f) time += animation.secondsLength;
		while (time > animation.secondsLength) time -= animation.secondsLength;
	}

	const VmdlFootWeightTrack* selectedTrack = FindFootWeightTrack(animation.name, footIndex);
	if (selectedTrack && !selectedTrack->weights.empty())
	{
		const auto& track = *selectedTrack;
		const float sample =
			animation.secondsLength > 0.00001f
				? std::clamp(time / animation.secondsLength, 0.0f, 1.0f) * static_cast<float>(track.weights.size() - 1)
				: 0.0f;
		const size_t index0 = static_cast<size_t>(sample);
		const size_t index1 = std::min(index0 + 1, track.weights.size() - 1);

		return std::clamp(
			std::lerp(track.weights[index0], track.weights[index1], sample - static_cast<float>(index0)), 0.0f, 1.0f);
	}

	return 0.0f;
}

std::string VMDLModel::MakeFootWeightTrackKey(const std::string& animationName, int footIndex)
{
	return animationName + "::FootWeight:" + std::to_string(footIndex);
}

VMDLModel::VmdlFootWeightTrack* VMDLModel::FindFootWeightTrack(const std::string& animationName, int footIndex)
{
	const std::string key = MakeFootWeightTrackKey(animationName, footIndex);

	for (auto& track : vmdlAnimationEditorData.footWeightTracks)
	{
		if (track.animationName == key) return &track;
	}

	return nullptr;
}

const VMDLModel::VmdlFootWeightTrack* VMDLModel::FindFootWeightTrack(
	const std::string& animationName, int footIndex) const
{
	const std::string key = MakeFootWeightTrackKey(animationName, footIndex);

	for (const auto& track : vmdlAnimationEditorData.footWeightTracks)
	{
		if (track.animationName == key) return &track;
	}

	return nullptr;
}

VMDLModel::VmdlFootWeightTrack& VMDLModel::GetOrCreateFootWeightTrack(const std::string& animationName, int footIndex)
{
	VmdlFootWeightTrack* track = FindFootWeightTrack(animationName, footIndex);
	if (!track)
	{
		track = &vmdlAnimationEditorData.footWeightTracks.emplace_back();
		track->animationName = MakeFootWeightTrackKey(animationName, footIndex);
	}
	if (track->sampleRate >= VmdlFootWeightTrack::DefaultSampleRate || track->weights.empty()) return *track;

	float length = 0.0f;

	for (const Animation& animation : animations)
	{
		if (animation.name != animationName) continue;

		length = animation.secondsLength;
		break;
	}
	if (length <= 0.0f) return *track;

	const int sampleCount =
		std::max(2, static_cast<int>(std::ceil(length * VmdlFootWeightTrack::DefaultSampleRate)) + 1);
	std::vector<float> weights(sampleCount);

	for (int i = 0; i < sampleCount; ++i)
	{
		const float sample =
			static_cast<float>(i) / static_cast<float>(sampleCount - 1) * static_cast<float>(track->weights.size() - 1);
		const size_t index0 = static_cast<size_t>(sample);
		const size_t index1 = std::min(index0 + 1, track->weights.size() - 1);
		weights[i] = std::lerp(track->weights[index0], track->weights[index1], sample - static_cast<float>(index0));
	}

	track->sampleRate = VmdlFootWeightTrack::DefaultSampleRate;
	track->weights = std::move(weights);

	return *track;
}

bool VMDLModel::GetColliderInitialActive(int colliderIndex) const
{
	if (colliderIndex < 0) return true;

	if (colliderIndex >= static_cast<int>(vmdlAnimationControlData.colliderInitialActive.size())) return true;

	return vmdlAnimationControlData.colliderInitialActive[colliderIndex] != 0;
}

void VMDLModel::SetColliderInitialActive(int colliderIndex, bool active)
{
	if (colliderIndex < 0) return;

	auto& values = vmdlAnimationControlData.colliderInitialActive;
	if (values.size() <= static_cast<size_t>(colliderIndex)) values.resize(colliderIndex + 1, 1);
	values[colliderIndex] = active ? 1 : 0;
}

bool VMDLModel::EvaluateColliderActive(int animationIndex, float time, int colliderIndex) const
{
	bool active = GetColliderInitialActive(colliderIndex);
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return active;

	const Animation& animation = animations[animationIndex];
	if (animation.secondsLength > 0.0f)
	{
		while (time < 0.0f) time += animation.secondsLength;
		while (time > animation.secondsLength) time -= animation.secondsLength;
	}

	for (const auto& track : vmdlAnimationControlData.colliderTracks)
	{
		if (track.animationName != animation.name || track.colliderIndex != colliderIndex) continue;

		for (const auto& key : track.keys)
		{
			if (key.seconds > time) break;

			active = key.value;
		}
		break;
	}

	return active;
}

VMDLModel::VmdlColliderAnimationTrack& VMDLModel::GetOrCreateColliderAnimationTrack(
	const std::string& animationName, int colliderIndex)
{
	for (auto& track : vmdlAnimationControlData.colliderTracks)
	{
		if (track.animationName == animationName && track.colliderIndex == colliderIndex) return track;
	}

	auto& track = vmdlAnimationControlData.colliderTracks.emplace_back();
	track.animationName = animationName;
	track.colliderIndex = colliderIndex;

	return track;
}

bool VMDLModel::GetTrailInitialActive(int trailIndex) const
{
	if (trailIndex < 0) return true;

	if (trailIndex >= static_cast<int>(vmdlTrailData.initialActive.size())) return true;

	return vmdlTrailData.initialActive[trailIndex] != 0;
}

void VMDLModel::SetTrailInitialActive(int trailIndex, bool active)
{
	if (trailIndex < 0) return;

	auto& values = vmdlTrailData.initialActive;
	if (values.size() <= static_cast<size_t>(trailIndex)) values.resize(trailIndex + 1, 1);
	values[trailIndex] = active ? 1 : 0;
}

bool VMDLModel::EvaluateTrailActive(int animationIndex, float time, int trailIndex) const
{
	bool active = GetTrailInitialActive(trailIndex);
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return active;

	const Animation& animation = animations[animationIndex];
	if (animation.secondsLength > 0.0f)
	{
		while (time < 0.0f) time += animation.secondsLength;
		while (time > animation.secondsLength) time -= animation.secondsLength;
	}

	for (const auto& track : vmdlTrailData.tracks)
	{
		if (track.animationName != animation.name || track.trailIndex != trailIndex) continue;

		for (const auto& key : track.keys)
		{
			if (key.seconds > time) break;

			active = key.value;
		}
		break;
	}

	return active;
}

VMDLModel::VmdlTrailAnimationTrack& VMDLModel::GetOrCreateTrailAnimationTrack(
	const std::string& animationName, int trailIndex)
{
	for (auto& track : vmdlTrailData.tracks)
	{
		if (track.animationName == animationName && track.trailIndex == trailIndex) return track;
	}

	auto& track = vmdlTrailData.tracks.emplace_back();
	track.animationName = animationName;
	track.trailIndex = trailIndex;

	return track;
}

bool VMDLModel::GetParticleInitialActive(int emitterIndex) const
{
	if (emitterIndex < 0) return false;

	if (emitterIndex >= static_cast<int>(vmdlParticleData.initialActive.size())) return false;

	return vmdlParticleData.initialActive[emitterIndex] != 0;
}

void VMDLModel::SetParticleInitialActive(int emitterIndex, bool active)
{
	if (emitterIndex < 0) return;

	auto& values = vmdlParticleData.initialActive;
	if (values.size() <= static_cast<size_t>(emitterIndex)) values.resize(emitterIndex + 1, 0);
	values[emitterIndex] = active ? 1 : 0;
}

bool VMDLModel::EvaluateParticleActive(int animationIndex, float time, int emitterIndex) const
{
	bool active = GetParticleInitialActive(emitterIndex);
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return active;

	const Animation& animation = animations[animationIndex];
	if (animation.secondsLength > 0.0f)
	{
		while (time < 0.0f) time += animation.secondsLength;
		while (time > animation.secondsLength) time -= animation.secondsLength;
	}

	for (const auto& track : vmdlParticleData.tracks)
	{
		if (track.animationName != animation.name || track.emitterIndex != emitterIndex) continue;

		for (const auto& key : track.keys)
		{
			if (key.seconds > time) break;

			active = key.value;
		}
		break;
	}

	return active;
}

VMDLModel::VmdlParticleAnimationTrack& VMDLModel::GetOrCreateParticleAnimationTrack(
	const std::string& animationName, int emitterIndex)
{
	for (auto& track : vmdlParticleData.tracks)
	{
		if (track.animationName == animationName && track.emitterIndex == emitterIndex) return track;
	}

	auto& track = vmdlParticleData.tracks.emplace_back();
	track.animationName = animationName;
	track.emitterIndex = emitterIndex;

	return track;
}

VMDLModel::VmdlMorphAnimationTrack& VMDLModel::GetOrCreateMorphAnimationTrack(const std::string& animationName)
{
	for (auto& track : vmdlAnimationControlData.morphTracks)
	{
		if (track.animationName == animationName) return track;
	}

	auto& track = vmdlAnimationControlData.morphTracks.emplace_back();
	track.animationName = animationName;

	return track;
}

const VMDLModel::VmdlMorphAnimationTrack* VMDLModel::FindMorphAnimationTrack(const std::string& animationName) const
{
	for (const auto& track : vmdlAnimationControlData.morphTracks)
	{
		if (track.animationName == animationName) return &track;
	}

	return nullptr;
}

void VMDLModel::CaptureRuntimeMorphVisibility()
{
	runtimeMorphVisibility.clear();
	runtimeMorphVisibility.reserve(meshes.size());

	for (const Mesh& mesh : meshes) runtimeMorphVisibility.push_back(mesh.isDraw ? 1 : 0);
}

bool VMDLModel::ApplyMorphToMeshes(int morphIndex)
{
	const auto& morphs = vmdlExtensionData.morphs;
	if (morphIndex < 0 || morphIndex >= static_cast<int>(morphs.size())) return false;

	const auto& visibility = morphs[morphIndex].meshVisibility;
	const size_t count = std::min(meshes.size(), visibility.size());

	for (size_t i = 0; i < count; ++i)
	{
		if (visibility[i] == 1) meshes[i].isDraw = true;
		else if (visibility[i] == 0) meshes[i].isDraw = false;
	}

	return true;
}

void VMDLModel::RestoreMorphVisibility(const std::vector<uint8_t>& visibility)
{
	const size_t count = std::min(meshes.size(), visibility.size());

	for (size_t i = 0; i < count; ++i) meshes[i].isDraw = visibility[i] != 0;
	CaptureRuntimeMorphVisibility();
}

void VMDLModel::RestoreRuntimeMorphVisibility()
{
	const size_t count = std::min(meshes.size(), runtimeMorphVisibility.size());

	for (size_t i = 0; i < count; ++i) meshes[i].isDraw = runtimeMorphVisibility[i] != 0;
}

void VMDLModel::ApplyMaterialAnimation(int animationIndex, float time, PBRRenderParams& params) const
{
	PROFILE_FUNCTION();

	for (int i = 0; i < static_cast<int>(materials.size()); ++i)
	{
		const auto value = EvaluateMaterialAnimation(animationIndex, time, i);
		if (!value) continue;

		auto& material = params.materials[materials[i].name];
		material.baseColor = value->baseColor;
		material.emissionColor = value->emissiveColor;
		material.metalness = value->metalness;
		material.roughness = value->roughness;
	}
}

void VMDLModel::RecordMaterialKey(int animationIndex, int materialIndex, float time)
{
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size()) || materialIndex < 0 ||
		materialIndex >= static_cast<int>(materials.size()))
		return;
	const std::string& name = animations[animationIndex].name;

	auto found = std::find_if(materialAnimationTracks.begin(), materialAnimationTracks.end(),
		[&](const auto& track) { return track.animationName == name && track.materialIndex == materialIndex; });
	if (found == materialAnimationTracks.end())
	{
		materialAnimationTracks.push_back({name, materialIndex, {}});
		found = std::prev(materialAnimationTracks.end());
	}

	const auto& material = materials[materialIndex];
	const VmdlMaterialKeyframe value{std::clamp(time, 0.0f, animations[animationIndex].secondsLength),
		material.parameters.Get<Color>("PBR", "baseColor", Color(1, 1, 1, 1)),
		material.parameters.Get<Color>("PBR", "emissiveColor", Color(0, 0, 0, 1)),
		material.parameters.Get<float>("PBR", "metalness", 0.0f),
		material.parameters.Get<float>("PBR", "roughness", 0.0f)};
	auto key = std::find_if(found->keys.begin(), found->keys.end(),
		[&](const auto& candidate) { return std::abs(candidate.seconds - value.seconds) < 0.0005f; });
	if (key == found->keys.end()) found->keys.push_back(value);
	else *key = value;
	std::sort(found->keys.begin(), found->keys.end(),
		[](const auto& left, const auto& right) { return left.seconds < right.seconds; });
}

std::optional<VMDLModel::VmdlMaterialKeyframe> VMDLModel::EvaluateMaterialAnimation(
	int animationIndex, float time, int materialIndex) const
{
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return std::nullopt;

	for (const auto& track : materialAnimationTracks)
	{
		if (track.animationName != animations[animationIndex].name || track.materialIndex != materialIndex ||
			track.keys.empty())
			continue;
		if (time <= track.keys.front().seconds) return track.keys.front();

		for (size_t i = 1; i < track.keys.size(); ++i)
		{
			const auto& right = track.keys[i];
			if (time > right.seconds) continue;

			const auto& left = track.keys[i - 1];
			const float t =
				std::clamp((time - left.seconds) / std::max(right.seconds - left.seconds, 0.00001f), 0.0f, 1.0f);

			return VmdlMaterialKeyframe{time, Color::Lerp(left.baseColor, right.baseColor, t),
				Color::Lerp(left.emissiveColor, right.emissiveColor, t), std::lerp(left.metalness, right.metalness, t),
				std::lerp(left.roughness, right.roughness, t)};
		}

		return track.keys.back();
	}

	return std::nullopt;
}

void VMDLModel::ApplyMorphAnimation(int animationIndex, float time)
{
	PROFILE_FUNCTION();
	RestoreRuntimeMorphVisibility();
	if (animationIndex < 0 || animationIndex >= static_cast<int>(animations.size())) return;

	const Animation& animation = animations[animationIndex];
	if (animation.secondsLength > 0.0f)
	{
		while (time < 0.0f) time += animation.secondsLength;
		while (time > animation.secondsLength) time -= animation.secondsLength;
	}

	const auto* track = FindMorphAnimationTrack(animation.name);
	if (!track) return;

	for (const auto& key : track->keys)
	{
		if (key.seconds > time) break;

		ApplyMorphToMeshes(key.morphIndex);
	}
}

std::vector<VMDLModel::VmdlMaterialData> VMDLModel::CaptureVmdlMaterialData() const
{
	std::vector<VmdlMaterialData> result;
	result.reserve(materials.size());

	for (const Material& material : materials)
	{
		auto& value = result.emplace_back();
		value.name = material.name;
		value.parameters = material.parameters;
		value.shaderId = material.shaderId;
		value.shaderPath = material.shaderPath;
		value.assetPath = material.assetPath;
		value.alphaCutoff = material.alphaCutoff;
		value.alphaMode = material.alphaMode;
		value.metalnessTextureFileName = material.parameters.GetTexture("metalnessMap").fileName;
		value.roughnessTextureFileName = material.parameters.GetTexture("roughnessMap").fileName;
		value.metalnessTextureDDS = material.parameters.GetTexture("metalnessMap").dds;
		value.roughnessTextureDDS = material.parameters.GetTexture("roughnessMap").dds;
		if (material.parameters.GetTexture("metalnessMap").assigned && value.metalnessTextureDDS.empty() &&
			FAILED(ConvertSRVToDDSBytes(Game::Graphics::Instance().GetDevice(),
				material.parameters.GetTexture("metalnessMap").view.Get(), value.metalnessTextureDDS)))
			Console::LogThrow("メタルネステクスチャの保存に失敗しました");
		if (material.parameters.GetTexture("roughnessMap").assigned && value.roughnessTextureDDS.empty() &&
			FAILED(ConvertSRVToDDSBytes(Game::Graphics::Instance().GetDevice(),
				material.parameters.GetTexture("roughnessMap").view.Get(), value.roughnessTextureDDS)))
			Console::LogThrow("ラフネステクスチャの保存に失敗しました");
	}

	return result;
}

void VMDLModel::ApplyVmdlMaterialData(const std::vector<VmdlMaterialData>& data)
{
	std::unordered_map<std::string, const VmdlMaterialData*> lookup;
	lookup.reserve(data.size());

	for (const VmdlMaterialData& value : data) lookup.emplace(value.name, &value);

	for (Material& material : materials)
	{
		const auto found = lookup.find(material.name);
		if (found == lookup.end()) continue;

		const VmdlMaterialData& value = *found->second;
		material.shaderId = value.shaderId;
		material.shaderPath = value.shaderPath;
		material.assetPath = value.assetPath;
		material.shader.reset();
		material.alphaCutoff = value.alphaCutoff;
		material.alphaMode = value.alphaMode;

		auto parameters = value.parameters;
		const auto shaderPath = material.shaderPath.empty()
									? (material.shaderId == ModelShaderId::Funky ? "FunkyPS.cso" : "PBRPS.cso")
									: material.shaderPath;
		MaterialManager::Instance().MigrateParameters(parameters, shaderPath);
		parameters.ApplyDefaults(material.parameters);
		material.parameters = std::move(parameters);
		material.parameters.GetTexture("metalnessMap").fileName = value.metalnessTextureFileName;
		material.parameters.GetTexture("roughnessMap").fileName = value.roughnessTextureFileName;
		material.parameters.GetTexture("metalnessMap").dds = value.metalnessTextureDDS;
		material.parameters.GetTexture("roughnessMap").dds = value.roughnessTextureDDS;
		material.parameters.GetTexture("metalnessMap").view.Reset();
		material.parameters.GetTexture("roughnessMap").view.Reset();
	}
}

bool VMDLModel::ReplaceGLBCache(const std::filesystem::path& filepath, float sampleRate, std::string* error)
{
	if (error) error->clear();
	// 入力を確認
	std::string extension = ToUpperAscii(ResourcePath::Text(filepath.extension()));
	if ((extension != ".GLB" && extension != ".GLTF") || !std::filesystem::exists(filepath))
	{
		if (error) *error = "The selected GLB file does not exist.";

		return false;
	}

	// 新GLBを先に読込、VMDL側の編集値は後で同名マテリアルへ戻す
	const std::vector<VmdlMaterialData> materialData = CaptureVmdlMaterialData();
	VMDLModel replacement(ResourcePath::Text(filepath).c_str(), sampleRate);

	for (Material& material : replacement.materials)
	{
		const auto old = std::find_if(
			materials.begin(), materials.end(), [&](const Material& value) { return value.name == material.name; });
		if (old == materials.end()) continue;

		material.parameters.Get<float>("PBR", "transmission", 0.0f) =
			old->parameters.Get<float>("PBR", "transmission", 0.0f);
		material.parameters.Get<float>("PBR", "indexOfRefraction", 1.5f) =
			old->parameters.Get<float>("PBR", "indexOfRefraction", 1.5f);
		material.parameters.Get<float>("PBR", "refractionDistance", 0.18f) =
			old->parameters.Get<float>("PBR", "refractionDistance", 0.18f);
		material.parameters.Get<float>("PBR", "crystalRoughness", 0.12f) =
			old->parameters.Get<float>("PBR", "crystalRoughness", 0.12f);
	}

	// VMSHの紐づけをメッシュ番号ではなく安定キーで新GLBへ移す
	const auto oldBindingKeys = BuildMeshBindingKeys(meshes, nodes, materials);
	const auto newBindingKeys = BuildMeshBindingKeys(replacement.meshes, replacement.nodes, replacement.materials);
	std::unordered_map<std::string, int> newMeshLookup;
	newMeshLookup.reserve(newBindingKeys.size());

	for (int i = 0; i < static_cast<int>(newBindingKeys.size()); ++i) newMeshLookup.emplace(newBindingKeys[i], i);

	std::vector<ExternalMeshGroup> remappedExternalGroups = externalMeshGroups;
	std::vector<uint8_t> claimedMeshes(replacement.meshes.size(), 0);

	for (ExternalMeshGroup& group : remappedExternalGroups)
	{
		if (group.meshKeys.size() != group.meshIndices.size())
		{
			group.meshKeys.clear();

			for (int oldIndex : group.meshIndices)
			{
				if (oldIndex < 0 || oldIndex >= static_cast<int>(oldBindingKeys.size()))
				{
					if (error) *error = "An existing VMSH binding is invalid.";

					return false;
				}

				group.meshKeys.push_back(oldBindingKeys[oldIndex]);
			}
		}

		std::vector<int> remappedIndices;
		remappedIndices.reserve(group.meshKeys.size());

		for (const std::string& key : group.meshKeys)
		{
			const auto found = newMeshLookup.find(key);
			if (found == newMeshLookup.end())
			{
				if (error) *error = "A VMSH mesh could not be matched by node and material name.";

				return false;
			}
			if (claimedMeshes[found->second] != 0)
			{
				if (error) *error = "Multiple VMSH bindings resolved to the same mesh.";

				return false;
			}

			claimedMeshes[found->second] = 1;
			remappedIndices.push_back(found->second);
		}

		group.meshIndices = std::move(remappedIndices);
	}

	// モーフの表示対象も同じ安定キーで新しいメッシュ番号へ移す
	for (VmdlMorph& morph : vmdlExtensionData.morphs)
	{
		std::vector<uint8_t> remappedVisibility(replacement.meshes.size(), 2);

		for (int oldIndex = 0; oldIndex < static_cast<int>(morph.meshVisibility.size()) &&
							   oldIndex < static_cast<int>(oldBindingKeys.size());
			++oldIndex)
		{
			const auto found = newMeshLookup.find(oldBindingKeys[oldIndex]);
			if (found != newMeshLookup.end()) remappedVisibility[found->second] = morph.meshVisibility[oldIndex];
		}

		morph.meshVisibility = std::move(remappedVisibility);
	}

	const std::vector<Node> oldNodes = nodes;
	// ノード名を索引化
	std::unordered_map<std::string, int> newNodeIndices;
	newNodeIndices.reserve(replacement.nodes.size());

	for (int i = 0; i < static_cast<int>(replacement.nodes.size()); ++i)
		newNodeIndices.emplace(replacement.nodes[i].name, i);
	auto remapNode = [&](int oldIndex) {
		if (oldIndex < 0 || oldIndex >= static_cast<int>(oldNodes.size())) return -1;

		const auto found = newNodeIndices.find(oldNodes[oldIndex].name);

		return found == newNodeIndices.end() ? -1 : found->second;
	};

	// 独自データを再接続
	for (auto& value : vmdlExtensionData.rigidBodies) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlExtensionData.colliders) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlExtensionData.springs) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlExtensionData.springColliders) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlTrailData.trails) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlParticleData.emitters) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlSoundData.sources) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlLightData.pointLights) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlPresentationData.cameraShakes) value.nodeIndex = remapNode(value.nodeIndex);
	for (auto& value : vmdlPresentationData.radialBlurs) value.nodeIndex = remapNode(value.nodeIndex);

	for (auto& track : materialAnimationTracks)
	{
		if (track.materialIndex < 0 || track.materialIndex >= static_cast<int>(materials.size()))
		{
			track.materialIndex = -1;
			continue;
		}

		const std::string& name = materials[track.materialIndex].name;

		const auto found = std::find_if(replacement.materials.begin(), replacement.materials.end(),
			[&](const Material& material) { return material.name == name; });
		track.materialIndex = found == replacement.materials.end()
								  ? -1
								  : static_cast<int>(std::distance(replacement.materials.begin(), found));
	}

	std::erase_if(materialAnimationTracks, [](const auto& track) { return track.materialIndex < 0; });

	// GLB部分を交換
	sourceMaterials = replacement.sourceMaterials;
	if (sourceMaterials.empty()) sourceMaterials = replacement.materials;
	materials = std::move(replacement.materials);
	meshes = std::move(replacement.meshes);
	nodes = std::move(replacement.nodes);
	animations = std::move(replacement.animations);
	externalMeshGroups = std::move(remappedExternalGroups);

	for (const ExternalMeshGroup& group : externalMeshGroups)
	{
		for (size_t slot = 0; slot < group.meshIndices.size(); ++slot)
		{
			Mesh& mesh = meshes[group.meshIndices[slot]];
			mesh.isDraw = slot < group.initialVisibility.size() && group.initialVisibility[slot] != 0;
			mesh.vertices.clear();
			mesh.indices.clear();
			mesh.vertices.shrink_to_fit();
			mesh.indices.shrink_to_fit();
			mesh.geometry.reset();
			mesh.indexCount = 0;
		}
	}

	ApplyVmdlMaterialData(materialData);

	for (auto& material : materials)
		BuildMaterialTextureResources(Game::Graphics::Instance().GetDevice(), filepath.parent_path(), material);
	RebuildRuntimeReferences();

	return true;
}

void VMDLModel::ApplyForwardDirectionCorrection()
{
	const Matrix correction = Matrix::CreateRotationY(DirectX::XM_PI);

	for (int nodeIndex = 0; nodeIndex < static_cast<int>(nodes.size()); ++nodeIndex)
	{
		Node& node = nodes[nodeIndex];
		if (node.parentIndex >= 0) continue;

		const Matrix local = Matrix::CreateScale(node.scale) * Matrix::CreateFromQuaternion(node.rotation) *
							 Matrix::CreateTranslation(node.position);
		(local * correction).Decompose(node.scale, node.rotation, node.position);
		node.rotation.Normalize();

		for (Animation& animation : animations)
		{
			if (nodeIndex >= static_cast<int>(animation.nodeAnims.size())) continue;

			NodeAnim& nodeAnimation = animation.nodeAnims[nodeIndex];

			for (VectorKeyframe& key : nodeAnimation.positionKeyframes)
				key.value = Vector3::Transform(key.value, correction);
			for (QuaternionKeyframe& key : nodeAnimation.rotationKeyframes)
			{
				key.value = Quaternion::CreateFromRotationMatrix(Matrix::CreateFromQuaternion(key.value) * correction);
				key.value.Normalize();
			}
		}
	}
}

bool VMDLModel::SaveVmdl()
{
	return SaveVmdl(modelCacheFilepath);
}

bool VMDLModel::SaveVmdl(const std::filesystem::path& filepath)
{
	if (filepath.empty()) return false;

	try
	{
		const auto destination = ResourceManager::ResolveSavePath(filepath);
		Serialize(ResourcePath::Text(destination).c_str());
		modelCacheFilepath = destination;

		return true;
	}
	catch (const std::exception&)
	{
		return false;
	}
}

void VMDLModel::SetNodePoses(const std::vector<NodePose>& nodePoses)
{
	for (size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		const NodePose& pose = nodePoses.at(nodeIndex);
		Node& node = nodes.at(nodeIndex);

		node.position = pose.position;
		node.rotation = pose.rotation;
		node.scale = pose.scale;
	}
}

void VMDLModel::GetNodePoses(std::vector<NodePose>& nodePoses) const
{
	if (nodePoses.size() != nodes.size())
	{
		nodePoses.resize(nodes.size());
	}

	for (size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		const Node& node = nodes.at(nodeIndex);
		NodePose& pose = nodePoses.at(nodeIndex);

		pose.position = node.position;
		pose.rotation = node.rotation;
		pose.scale = node.scale;
	}
}

SerialDocument& VMDLModel::GetSerialDocument()
{
	NormalizeAttachmentNames();
	NormalizeMorphNames();

	const auto bindingKeys = BuildMeshBindingKeys(meshes, nodes, materials);

	for (ExternalMeshGroup& group : externalMeshGroups)
	{
		if (group.cacheMeshIndices.size() != group.meshIndices.size())
		{
			group.cacheMeshIndices.resize(group.meshIndices.size());
			std::iota(group.cacheMeshIndices.begin(), group.cacheMeshIndices.end(), 0);
		}

		group.meshKeys.clear();

		for (int meshIndex : group.meshIndices)
		{
			if (meshIndex < 0 || meshIndex >= static_cast<int>(bindingKeys.size()))
				Console::LogThrow("VMDLの外部メッシュ番号が不正です");
			group.meshKeys.push_back(bindingKeys[meshIndex]);
		}
	}

	if (!serialDocument) serialDocument = std::make_shared<SerialDocument>();
	else if (serialDocument.use_count() > 1) serialDocument = std::make_shared<SerialDocument>(*serialDocument);
	auto& document = *serialDocument;
	document.type = "VMDL";
	document.root.name = "VMDL";
	document.root.understood = true;

	auto& geometry = document.root.Field("geometry");
	if (geometry.kind != SerialKind::Deleted && geometry.error.empty())
	{
		std::ostringstream stream(std::ios::binary);
		cereal::BinaryOutputArchive archive(stream);
		archive(nodes, sourceMaterials.empty() ? materials : sourceMaterials, meshes, animations);

		const auto bytes = stream.str();
		geometry.kind = SerialKind::Bytes;
		geometry.data.assign(bytes.begin(), bytes.end());
		geometry.understood = true;
	}

	auto materialData = CaptureVmdlMaterialData();
	if (auto* previous = document.root.Find(SerialNode::FieldId("materialData")))
		for (auto& material : materialData)
			for (const auto& item : previous->children)
				if (item.name == material.name)
				{
					material.serialIdentity = item.id;
					break;
				}

	SerialOutputArchive archive(document.root);
	archive(CEREAL_NVP(materialData), CEREAL_NVP(vmdlExtensionData), CEREAL_NVP(vmdlIKSettings),
		CEREAL_NVP(vmdlIKPoles), CEREAL_NVP(vmdlIKRaySettings), CEREAL_NVP(vmdlMultiLegIKSettings),
		CEREAL_NVP(vmdlAnimationEditorData), CEREAL_NVP(vmdlAnimationControlData), CEREAL_NVP(vmdlTrailData),
		CEREAL_NVP(vmdlParticleData), CEREAL_NVP(vmdlSoundData), CEREAL_NVP(vmdlLightData),
		CEREAL_NVP(vmdlPresentationData), CEREAL_NVP(externalMeshGroups), CEREAL_NVP(materialAnimationTracks),
		CEREAL_NVP(modelScale));
	return document;
}

void VMDLModel::Serialize(const char* filename)
{
	PROFILE_FUNCTION();
	GetSerialDocument().Save(ResourcePath::Path(filename));
}

void VMDLModel::Deserialize(const char* filename)
{
	PROFILE_FUNCTION();
	std::ifstream fileStream(ResourcePath::Path(filename), std::ios::binary);
	if (!fileStream.is_open()) Console::LogThrow("VMDLModel fileが見つかりません: " + std::string(filename));
	Deserialize(fileStream);
}

void VMDLModel::Deserialize(std::istream& fileStream)
{
	PROFILE_FUNCTION();
	serialDocument = std::make_shared<SerialDocument>();
	serialDocument->Load(fileStream, "VMDL");

	auto& root = serialDocument->root;
	auto* geometry = root.Find(SerialNode::FieldId("geometry"));
	if (!geometry || geometry->kind != SerialKind::Bytes) Console::LogThrow("VMDLの形状データが存在しないか非対応です");

	std::istringstream stream(std::string(geometry->data.begin(), geometry->data.end()), std::ios::binary);
	cereal::BinaryInputArchive binary(stream);
	binary(nodes, materials, meshes, animations);
	geometry->understood = true;
	std::vector<VmdlMaterialData> materialData;
	SerialInputArchive archive(root);
	archive(CEREAL_NVP(materialData), CEREAL_NVP(vmdlExtensionData), CEREAL_NVP(vmdlIKSettings),
		CEREAL_NVP(vmdlIKPoles), CEREAL_NVP(vmdlIKRaySettings), CEREAL_NVP(vmdlMultiLegIKSettings),
		CEREAL_NVP(vmdlAnimationEditorData), CEREAL_NVP(vmdlAnimationControlData), CEREAL_NVP(vmdlTrailData),
		CEREAL_NVP(vmdlParticleData), CEREAL_NVP(vmdlSoundData), CEREAL_NVP(vmdlLightData),
		CEREAL_NVP(vmdlPresentationData), CEREAL_NVP(externalMeshGroups), CEREAL_NVP(materialAnimationTracks),
		CEREAL_NVP(modelScale));
	sourceMaterials = materials;
	ApplyVmdlMaterialData(materialData);
	Set_modelScale(modelScale);
	NormalizeAttachmentNames();
	NormalizeVmdlIKRaySettings();
	NormalizeMorphNames();
	// 既知のジオメトリはモデル側に展開済み通常実行では原本を二重保持しない
	geometry->data.clear();
	geometry->data.shrink_to_fit();
}
