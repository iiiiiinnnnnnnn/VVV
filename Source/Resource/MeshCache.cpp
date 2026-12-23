#include "Rendering/Memory/GPUMemoryManager.h"
#include "Core/Foundation/Console.h"
#include "MeshCache.h"

#include <compressapi.h>

#include "ResourceManager.h"
#include "Rendering/Core/Graphics.h"

namespace
{
// エラー文字列を設定して失敗を返す
bool FailMeshCacheSave(std::string* error, const std::string& message)
{
	if (error) *error = message;

	return false;
}
} // namespace

void MeshCache::SyncMaterialsFrom(const VMDLModel& source)
{
	const auto& sourceMaterials = source.Get_materials();

	for (VMDLModel::Material& target : materials)
	{
		const auto found = std::find_if(sourceMaterials.begin(), sourceMaterials.end(),
			[&](const VMDLModel::Material& material) { return material.name == target.name; });
		if (found == sourceMaterials.end()) continue;

		target.shaderId = found->shaderId;
		target.shaderPath = found->shaderPath;
		target.assetPath = found->assetPath;
		target.shader = found->shader;
		target.parameters = found->parameters;
		target.alphaCutoff = found->alphaCutoff;
		target.alphaMode = found->alphaMode;
	}
}

// 装備キャッシュを読込み、本体モデルの骨へ接続する
MeshCache::MeshCache(
	const std::filesystem::path& filepath, VMDLModel& skeleton, const std::string& fallbackNodeName, bool retainCpuData)
{
	// 圧縮データを読込
	std::ifstream input(filepath, std::ios::binary);
	if (!input) Console::LogThrow("MeshCache fileが見つかりません");

	std::array<char, 8> magic{};
	uint32_t version = 0;
	uint64_t sourceSize = 0;
	uint64_t compressedSize = 0;
	input.read(magic.data(), magic.size());
	input.read(reinterpret_cast<char*>(&version), sizeof(version));
	input.read(reinterpret_cast<char*>(&sourceSize), sizeof(sourceSize));
	input.read(reinterpret_cast<char*>(&compressedSize), sizeof(compressedSize));
	static constexpr std::array<char, 8> expected = {'M', 'E', 'S', 'H', 'C', 'C', 'H', '\0'};
	if (!input || magic != expected || (version != 1 && version != 2 && version != 3) || sourceSize == 0 ||
		sourceSize > std::numeric_limits<uint32_t>::max() || compressedSize == 0)
		Console::LogThrow("MeshCacheヘッダーが不正です");
	std::vector<uint8_t> compressedData(static_cast<size_t>(compressedSize));
	input.read(reinterpret_cast<char*>(compressedData.data()), compressedData.size());
	if (!input) Console::LogThrow("MeshCacheデータが途中で切れています");

	// バイナリを展開
	DECOMPRESSOR_HANDLE decompressor = nullptr;
	if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &decompressor))
		Console::LogThrow("MeshCache展開器の作成に失敗しました");
	std::vector<uint8_t> sourceData(static_cast<size_t>(sourceSize));
	SIZE_T writtenSize = 0;
	if (!Decompress(decompressor, compressedData.data(), compressedData.size(), sourceData.data(), sourceData.size(),
			&writtenSize) ||
		writtenSize != sourceData.size())
	{
		CloseDecompressor(decompressor);
		Console::LogThrow("MeshCacheの展開に失敗しました");
	}

	CloseDecompressor(decompressor);

	// 保存データを復元
	std::vector<std::string> meshNodeNames;
	std::vector<std::vector<std::string>> boneNodeNames;
	std::vector<VMDLModel::MaterialPbrSettings> pbrSettings;
	std::vector<VMDLModel::MaterialVMatSettings> vmatSettings;
	std::istringstream stream(std::string(reinterpret_cast<const char*>(sourceData.data()), sourceData.size()),
		std::ios::binary | std::ios::in);
	{
		cereal::BinaryInputArchive archive(stream);
		archive(materials, meshes, meshNodeNames, boneNodeNames);
		if (version == 1) archive(pbrSettings, vmatSettings);
		else
		{
			std::vector<MaterialMap> parameters;
			std::vector<ModelShaderId> shaderIds;
			archive(parameters, shaderIds);
			std::vector<std::string> shaderPaths, assetPaths;
			if (version >= 3) archive(shaderPaths, assetPaths);
			if (version >= 3 && (shaderPaths.size() != materials.size() || assetPaths.size() != materials.size()))
				Console::LogThrow("MeshCacheのシェーダーパスが不正です");
			if (parameters.size() != materials.size() || shaderIds.size() != materials.size())
				Console::LogThrow("MeshCacheのマテリアルデータが不正です");
			for (size_t i = 0; i < materials.size(); ++i)
			{
				parameters[i].ApplyDefaults(materials[i].parameters);
				materials[i].parameters = std::move(parameters[i]);
				materials[i].shaderId = shaderIds[i];
				if (version >= 3)
				{
					materials[i].shaderPath = shaderPaths[i];
					materials[i].assetPath = assetPaths[i];
				}
			}
		}
	}
	if (meshes.size() != meshNodeNames.size() || meshes.size() != boneNodeNames.size())
		Console::LogThrow("MeshCacheの関連付けデータが不正です");
	for (size_t i = 0; i < materials.size(); ++i)
	{
		if (i < pbrSettings.size())
		{
			materials[i].parameters.Get<float>("PBR", "occlusion", 1.0f) = pbrSettings[i].occlusion;
			materials[i].parameters.Get<float>("PBR", "shadowStrength", 1.0f) = pbrSettings[i].shadowStrength;
		}
		if (i < vmatSettings.size())
		{
			materials[i].parameters.Get<Color>("PBR", "fresnelColor", Color(1, 1, 1, 0)) = vmatSettings[i].fresnelColor;
			materials[i].parameters.Get<float>("PBR", "fresnelPower", 0.0f) = vmatSettings[i].fresnelPower;
			materials[i].parameters.Get<float>("PBR", "fresnelStrength", 0.0f) = vmatSettings[i].fresnelStrength;
			materials[i].parameters.Get<int>("PBR", "isFlatShading", 0) = vmatSettings[i].isFlatShading;
		}
	}

	// 本体の骨へ接続
	if (skeleton.Get_nodes().empty()) Console::LogThrow("MeshCacheのスケルトンが空です");

	int fallbackNodeIndex = fallbackNodeName.empty() ? -1 : skeleton.GetNodeIndex(fallbackNodeName.c_str());
	if (!fallbackNodeName.empty() && fallbackNodeIndex < 0)
		Console::LogThrow("MeshCache fallback nodeが見つかりません: " + fallbackNodeName);
	if (fallbackNodeIndex < 0)
	{
		for (int i = 0; i < static_cast<int>(skeleton.Get_nodes().size()); ++i)
		{
			if (skeleton.Get_nodes()[i].parentIndex < 0)
			{
				fallbackNodeIndex = i;
				break;
			}
		}
	}
	if (fallbackNodeIndex < 0) fallbackNodeIndex = 0;

	auto* device = Game::Graphics::Instance().GetDevice();

	for (VMDLModel::Material& material : materials)
	{
		skeleton.BuildMaterialTextureResources(device, filepath.parent_path(), material);
		if (!retainCpuData)
		{
			// GPU転送後の埋め込み画像を解放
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
		}
	}

	for (size_t meshIndex = 0; meshIndex < meshes.size(); ++meshIndex)
	{
		VMDLModel::Mesh& mesh = meshes[meshIndex];
		if (mesh.vertices.empty() || mesh.indices.empty() ||
			mesh.vertices.size() > UINT_MAX / sizeof(VMDLModel::Vertex) ||
			mesh.indices.size() > UINT_MAX / sizeof(uint32_t) || mesh.materialIndex < 0 ||
			mesh.materialIndex >= static_cast<int>(materials.size()) ||
			mesh.bones.size() != boneNodeNames[meshIndex].size() || mesh.bones.size() > 256)
			Console::LogThrow("MeshCacheのメッシュデータが不正です");

		mesh.material = &materials[mesh.materialIndex];
		mesh.nodeIndex = skeleton.GetNodeIndex(meshNodeNames[meshIndex].c_str());
		if (mesh.nodeIndex < 0) mesh.nodeIndex = fallbackNodeIndex;
		mesh.node = &skeleton.Get_nodes()[mesh.nodeIndex];

		for (size_t boneIndex = 0; boneIndex < mesh.bones.size(); ++boneIndex)
		{
			VMDLModel::Bone& bone = mesh.bones[boneIndex];
			bone.nodeIndex = skeleton.GetNodeIndex(boneNodeNames[meshIndex][boneIndex].c_str());
			if (bone.nodeIndex < 0)
				Console::LogThrow("MeshCache boneが見つかりません: " + boneNodeNames[meshIndex][boneIndex]);
			bone.node = &skeleton.Get_nodes()[bone.nodeIndex];
		}

		// GPUバッファを生成
		mesh.geometry = GPUMemoryManager::Instance().CreateMeshGeometry(device, mesh.vertices.data(),
			static_cast<UINT>(sizeof(VMDLModel::Vertex) * mesh.vertices.size()), mesh.indices.data(),
			static_cast<UINT>(sizeof(uint32_t) * mesh.indices.size()));

		mesh.indexCount = static_cast<uint32_t>(mesh.indices.size());
		if (!retainCpuData)
		{
			// GPU転送後のCPUメッシュを解放
			mesh.vertices.clear();
			mesh.indices.clear();
			mesh.vertices.shrink_to_fit();
			mesh.indices.shrink_to_fit();
		}
	}
}

// 指定した複数メッシュを一つの装備キャッシュへ保存する
bool MeshCache::Save(const std::filesystem::path& filepath, const VMDLModel& source,
	const std::vector<int>& meshIndices, std::string* error)
{
	if (error) error->clear();
	if (filepath.empty()) return FailMeshCacheSave(error, "Save path is empty.");

	if (meshIndices.empty()) return FailMeshCacheSave(error, "No meshes are selected.");

	try
	{
		std::vector<VMDLModel::Material> cacheMaterials;
		std::vector<VMDLModel::Mesh> cacheMeshes;
		std::vector<std::string> meshNodeNames;
		std::vector<std::vector<std::string>> boneNodeNames;
		std::vector<MaterialMap> parameters;
		std::vector<ModelShaderId> shaderIds;
		std::vector<std::string> shaderPaths, assetPaths;
		std::unordered_map<int, int> materialRemap;
		cacheMeshes.reserve(meshIndices.size());
		meshNodeNames.reserve(meshIndices.size());
		boneNodeNames.reserve(meshIndices.size());

		for (int meshIndex : meshIndices)
		{
			if (meshIndex < 0 || meshIndex >= static_cast<int>(source.meshes.size()))
				Console::LogThrow("選択したメッシュ番号が不正です");
			const VMDLModel::Mesh& sourceMesh = source.meshes[meshIndex];
			if (sourceMesh.vertices.empty() || sourceMesh.indices.empty())
				Console::LogThrow("選択したメッシュにCPU頂点データがありません");
			if (sourceMesh.nodeIndex < 0 || sourceMesh.nodeIndex >= static_cast<int>(source.nodes.size()))
				Console::LogThrow("選択したメッシュのノードが不正です");
			if (sourceMesh.materialIndex < 0 || sourceMesh.materialIndex >= static_cast<int>(source.materials.size()))
				Console::LogThrow("選択したメッシュのマテリアルが不正です");

			int cacheMaterialIndex = -1;
			const auto foundMaterial = materialRemap.find(sourceMesh.materialIndex);
			if (foundMaterial != materialRemap.end())
			{
				cacheMaterialIndex = foundMaterial->second;
			}
			else
			{
				cacheMaterialIndex = static_cast<int>(cacheMaterials.size());
				materialRemap.emplace(sourceMesh.materialIndex, cacheMaterialIndex);
				const VMDLModel::Material& material = source.materials[sourceMesh.materialIndex];
				VMDLModel::Material cacheMaterial = material;

				auto* device = Game::Graphics::Instance().GetDevice();
				const auto directory = filepath.parent_path();
				const auto rebuildTexture = [device, &directory](bool hasTexture, const std::string& filename,
												ID3D11ShaderResourceView* srv, std::vector<uint8_t>& dds) {
					if (hasTexture) VMDLModel::BuildEmbeddedDDSFromFileOrSRV(device, directory, filename, srv, dds);
					else dds.clear();
				};
				rebuildTexture(cacheMaterial.parameters.GetTexture("baseMap").assigned,
					cacheMaterial.parameters.GetTexture("baseMap").fileName,
					cacheMaterial.parameters.GetTexture("baseMap").view.Get(),
					cacheMaterial.parameters.GetTexture("baseMap").dds);
				rebuildTexture(cacheMaterial.parameters.GetTexture("normalMap").assigned,
					cacheMaterial.parameters.GetTexture("normalMap").fileName,
					cacheMaterial.parameters.GetTexture("normalMap").view.Get(),
					cacheMaterial.parameters.GetTexture("normalMap").dds);
				rebuildTexture(cacheMaterial.parameters.GetTexture("emissiveMap").assigned,
					cacheMaterial.parameters.GetTexture("emissiveMap").fileName,
					cacheMaterial.parameters.GetTexture("emissiveMap").view.Get(),
					cacheMaterial.parameters.GetTexture("emissiveMap").dds);
				rebuildTexture(cacheMaterial.parameters.GetTexture("occlusionMap").assigned,
					cacheMaterial.parameters.GetTexture("occlusionMap").fileName,
					cacheMaterial.parameters.GetTexture("occlusionMap").view.Get(),
					cacheMaterial.parameters.GetTexture("occlusionMap").dds);

				// 装備キャッシュの固定バイナリにはglTF互換のG/B形式で格納する
				if (cacheMaterial.parameters.GetTexture("metalnessMap").assigned ||
					cacheMaterial.parameters.GetTexture("roughnessMap").assigned)
				{
					cacheMaterial.parameters.GetTexture("metalnessRoughnessMap").dds =
						VMDLModel::PackMetalnessRoughnessTexture(cacheMaterial);
					cacheMaterial.parameters.GetTexture("metalnessRoughnessMap").fileName =
						"PackedMetalnessRoughness.dds";
				}

				cacheMaterials.push_back(std::move(cacheMaterial));
				parameters.push_back(material.parameters);
				shaderIds.push_back(material.shaderId);
				shaderPaths.push_back(material.shaderPath);
				assetPaths.push_back(material.assetPath);
			}

			VMDLModel::Mesh mesh = sourceMesh;
			mesh.materialIndex = cacheMaterialIndex;
			mesh.material = nullptr;
			mesh.node = nullptr;
			mesh.geometry.reset();

			for (VMDLModel::Bone& bone : mesh.bones) bone.node = nullptr;
			cacheMeshes.push_back(std::move(mesh));
			meshNodeNames.push_back(source.nodes[sourceMesh.nodeIndex].name);

			auto& names = boneNodeNames.emplace_back();
			names.reserve(sourceMesh.bones.size());

			for (const VMDLModel::Bone& bone : sourceMesh.bones)
			{
				if (bone.nodeIndex < 0 || bone.nodeIndex >= static_cast<int>(source.nodes.size()))
					Console::LogThrow("選択したメッシュのボーンが不正です");
				names.push_back(source.nodes[bone.nodeIndex].name);
			}
		}

		std::ostringstream sourceStream(std::ios::binary | std::ios::out);
		{
			cereal::BinaryOutputArchive archive(sourceStream);
			archive(cacheMaterials, cacheMeshes, meshNodeNames, boneNodeNames, parameters, shaderIds, shaderPaths,
				assetPaths);
		}

		const std::string sourceData = sourceStream.str();
		if (sourceData.empty() || sourceData.size() > std::numeric_limits<uint32_t>::max())
			Console::LogThrow("MeshCacheの入力データが大きすぎます");

		COMPRESSOR_HANDLE compressor = nullptr;
		if (!CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &compressor))
			Console::LogThrow("MeshCache圧縮器の作成に失敗しました");

		SIZE_T compressedSize = 0;
		Compress(compressor, sourceData.data(), sourceData.size(), nullptr, 0, &compressedSize);
		if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || compressedSize == 0)
		{
			CloseCompressor(compressor);
			Console::LogThrow("MeshCache圧縮サイズの計算に失敗しました");
		}

		std::vector<uint8_t> compressedData(compressedSize);
		if (!Compress(compressor, sourceData.data(), sourceData.size(), compressedData.data(), compressedData.size(),
				&compressedSize))
		{
			CloseCompressor(compressor);
			Console::LogThrow("MeshCacheの圧縮に失敗しました");
		}

		CloseCompressor(compressor);
		compressedData.resize(compressedSize);

		ResourceManager::Instance().SaveResourceFile(filepath, [&](const std::filesystem::path& destination) {
			std::ofstream output(destination, std::ios::binary | std::ios::trunc);
			if (!output) Console::LogThrow("MeshCacheの出力先を開けません");

			static constexpr std::array<char, 8> magic = {'M', 'E', 'S', 'H', 'C', 'C', 'H', '\0'};
			const uint32_t version = 3;
			const uint64_t sourceSize = sourceData.size();
			const uint64_t storedCompressedSize = compressedData.size();
			output.write(magic.data(), magic.size());
			output.write(reinterpret_cast<const char*>(&version), sizeof(version));
			output.write(reinterpret_cast<const char*>(&sourceSize), sizeof(sourceSize));
			output.write(reinterpret_cast<const char*>(&storedCompressedSize), sizeof(storedCompressedSize));
			output.write(reinterpret_cast<const char*>(compressedData.data()), compressedData.size());
			if (!output.good()) Console::LogThrow("MeshCache出力の書き込みに失敗しました");

			output.close();
			if (!output) Console::LogThrow("MeshCache出力のクローズに失敗しました");
		});

		return true;
	}
	catch (const std::exception& exception)
	{
		return FailMeshCacheSave(error, exception.what());
	}
}
