#include "Rendering/Shader/ModelMaterialParameters.h"
#include <array>
#include "Core/Foundation/Logger.h"
#include <cmath>
#include <fstream>
#include "Core/Foundation/Json.h"
// tinygltfにもプロジェクト共通のJSONを使用する。
#define TINYGLTF_NO_INCLUDE_JSON
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_MSC_SECURE_CRT

#include "Application/SettingsAndDebug/DebugUtil.h"
#include "Resource/Texture.h"
#include "Resource/ResourceManager.h"
#include "Resource/EmbeddedResources.h"
#include "Resource/GLTFImporter.h"
#include "Core/Foundation/BinaryFile.h"
#include <DirectXTex.h>

#include "Gameplay/Lighting/LightManager.h"

bool LoadImageData(tinygltf::Image*, const int, std::string*,
	std::string*, int, int,
	const unsigned char*, int,
	void* user_pointer)
{
	return true;
}

namespace
{
	struct BoneInfluence
	{
		uint32_t index = 0;
		float weight = 0.0f;
	};

	bool BuildTriangleList(std::vector<uint32_t>& indices, int mode, size_t vertexCount)
	{
		std::vector<uint32_t> triangles;
		const auto addTriangle = [&](uint32_t a, uint32_t b, uint32_t c)
		{
			if (a >= vertexCount || b >= vertexCount || c >= vertexCount) return;
			if (a == b || b == c || c == a) return;
			triangles.push_back(a);
			triangles.push_back(b);
			triangles.push_back(c);
		};

		switch (mode)
		{
		case TINYGLTF_MODE_TRIANGLES:
			for (size_t i = 0; i + 2 < indices.size(); i += 3)
				addTriangle(indices[i], indices[i + 1], indices[i + 2]);
			break;
		case TINYGLTF_MODE_TRIANGLE_STRIP:
			for (size_t i = 2; i < indices.size(); ++i)
			{
				if ((i & 1) == 0) addTriangle(indices[i - 2], indices[i - 1], indices[i]);
				else addTriangle(indices[i - 1], indices[i - 2], indices[i]);
			}
			break;
		case TINYGLTF_MODE_TRIANGLE_FAN:
			for (size_t i = 2; i < indices.size(); ++i)
				addTriangle(indices[0], indices[i - 1], indices[i]);
			break;
		default:
			return false;
		}

		indices = std::move(triangles);
		return !indices.empty();
	}

	void NormalizeBoneWeights(VMDLModel::Vertex& vertex)
	{
		float weightSum =
			vertex.boneWeight.x +
			vertex.boneWeight.y +
			vertex.boneWeight.z +
			vertex.boneWeight.w;

		if (weightSum <= 0.00001f)
		{
			vertex.boneWeight = {1, 0, 0, 0};
			vertex.boneIndex = {0, 0, 0, 0};
			return;
		}

		vertex.boneWeight.x /= weightSum;
		vertex.boneWeight.y /= weightSum;
		vertex.boneWeight.z /= weightSum;
		vertex.boneWeight.w /= weightSum;
	}

	void PackTopBoneInfluences(
		VMDLModel::Vertex& vertex,
		const DirectX::XMUINT4& extraIndex,
		const Vector4& extraWeight)
	{
		std::array<BoneInfluence, 8> influences =
		{
			BoneInfluence{vertex.boneIndex.x, std::max(vertex.boneWeight.x, 0.0f)},
			BoneInfluence{vertex.boneIndex.y, std::max(vertex.boneWeight.y, 0.0f)},
			BoneInfluence{vertex.boneIndex.z, std::max(vertex.boneWeight.z, 0.0f)},
			BoneInfluence{vertex.boneIndex.w, std::max(vertex.boneWeight.w, 0.0f)},
			BoneInfluence{extraIndex.x, std::max(extraWeight.x, 0.0f)},
			BoneInfluence{extraIndex.y, std::max(extraWeight.y, 0.0f)},
			BoneInfluence{extraIndex.z, std::max(extraWeight.z, 0.0f)},
			BoneInfluence{extraIndex.w, std::max(extraWeight.w, 0.0f)}
		};

		std::sort(
			influences.begin(),
			influences.end(),
			[](const BoneInfluence& a, const BoneInfluence& b)
			{
				return a.weight > b.weight;
			}
		);

		vertex.boneIndex =
		{
			influences[0].index,
			influences[1].index,
			influences[2].index,
			influences[3].index
		};
		vertex.boneWeight =
		{
			influences[0].weight,
			influences[1].weight,
			influences[2].weight,
			influences[3].weight
		};

		NormalizeBoneWeights(vertex);
	}
}

// コンストラクタ
GLTFImporter::GLTFImporter(const char* filename)
	: filepath(filename) 
{
	if (!std::filesystem::exists(filepath))
		throw std::runtime_error("GLB file not found");

	// 拡張子取得
	std::string extension = filepath.extension().string();
	std::transform(extension.begin(), extension.end(), extension.begin(), tolower);	// 小文字化

	tinygltf::TinyGLTF gltf;

	// 勝手にイメージを読み込まないようにする
	gltf.SetImageLoader(LoadImageData, this);

	// KHR_lights_punctual を有効化
	gltf.SetStoreOriginalJSONForExtrasAndExtensions(true);

	std::string error, warning;
	bool result = false;
	if (extension == ".glb")
	{
		// 日本語パスでも読めるように先にメモリへ読込
		const auto file = BinaryFile::Read(filepath, UINT_MAX);
		if (file.IsValid() && file.GetSize())
		{
			const auto& data = file.GetData();
			result = gltf.LoadBinaryFromMemory(
				&gltfModel, &error, &warning, data.data(),
				static_cast<unsigned int>(data.size()), filepath.parent_path().string());
		}
		if (!result && error.empty()) error = "Failed to read GLB file";
	}
	else if (extension == ".gltf")
	{
		result = gltf.LoadASCIIFromFile(&gltfModel, &error, &warning, filepath.string());
	}
	if (!warning.empty())
	{
		Log(warning.c_str());
	}
	if (!result)
	{
		Log(error.c_str());
		throw std::runtime_error(error.empty() ? "Failed to import GLB" : error);
	}
}

// ノードデータを読み込み
void GLTFImporter::LoadNodes(NodeList& nodes)
{
	/*VMDLModel::Node& node = nodes.emplace_back();
	node.name = filepath.filename().stem().string();*/

	nodes.resize(gltfModel.nodes.size());
	for (size_t gltfNodeIndex = 0; gltfNodeIndex < nodes.size(); ++gltfNodeIndex)
	{
		const tinygltf::Node& gltfNode = gltfModel.nodes.at(gltfNodeIndex);
		VMDLModel::Node& node = nodes.at(gltfNodeIndex);

		// データ取得
		node.name = gltfNode.name;
		
		for (int gltfChildNodeIndex : gltfNode.children)
		{
			nodes.at(gltfChildNodeIndex).parentIndex = static_cast<int>(gltfNodeIndex);
		}

		if (!gltfNode.matrix.empty())
		{
			Matrix m = Conv::ToMatrix(gltfNode.matrix);
			m.Decompose(node.scale, node.rotation, node.position);
		}
		else
		{
			if (gltfNode.scale.size() > 0)
			{
				node.scale = Conv::ToVector3(gltfNode.scale);
			}
			if (gltfNode.rotation.size() > 0)
			{
				node.rotation = Conv::ToQuaternion(gltfNode.rotation);
			}
			if (gltfNode.translation.size() > 0)
			{
				node.position = Conv::ToVector3(gltfNode.translation);
			}
		}
		// 座標系変換
		ConvertNodeAxisSystem(node);
	}
}

// メッシュデータを読み込み
void GLTFImporter::LoadMeshes(MeshList& meshes, const NodeList& nodes)
{
	for (int gltfNodeIndex = 0; gltfNodeIndex < gltfModel.nodes.size(); ++gltfNodeIndex)
	{
		const tinygltf::Node& gltfNode = gltfModel.nodes.at(gltfNodeIndex);
		if (gltfNode.mesh < 0) continue;

		const tinygltf::Mesh& gltfMesh = gltfModel.meshes.at(gltfNode.mesh);
				
		for (const tinygltf::Primitive& gltfPrimitive : gltfMesh.primitives)
		{
			const int primitiveMode = gltfPrimitive.mode < 0 ? TINYGLTF_MODE_TRIANGLES : gltfPrimitive.mode;
			if (primitiveMode != TINYGLTF_MODE_TRIANGLES &&
				primitiveMode != TINYGLTF_MODE_TRIANGLE_STRIP &&
				primitiveMode != TINYGLTF_MODE_TRIANGLE_FAN) continue;

			VMDLModel::Mesh& mesh = meshes.emplace_back();
			mesh.nodeIndex = gltfNodeIndex;
			mesh.materialIndex = gltfPrimitive.material;

			// ボーン
			if (gltfNode.skin >= 0)
			{
				const tinygltf::Skin& gltfSkin = gltfModel.skins.at(gltfNode.skin);
				const tinygltf::Accessor& gltfAccessor = gltfModel.accessors.at(gltfSkin.inverseBindMatrices);
				const tinygltf::BufferView& gltfBufferView = gltfModel.bufferViews.at(gltfAccessor.bufferView);

				for (int i = 0; i < gltfAccessor.count; ++i)
				{
					VMDLModel::Bone& bone = mesh.bones.emplace_back();
					const DirectX::XMFLOAT4X4* offsetTransforms = reinterpret_cast<const DirectX::XMFLOAT4X4*>(gltfModel.buffers.at(gltfBufferView.buffer).data.data() + gltfBufferView.byteOffset + gltfAccessor.byteOffset);
					bone.offsetTransform = offsetTransforms[i];
					bone.nodeIndex = gltfSkin.joints.at(i);
				}
			}

			// インデックスバッファ
			if (gltfPrimitive.indices >= 0)
			{
				const tinygltf::Accessor& gltfAccessor = gltfModel.accessors.at(gltfPrimitive.indices);
				const tinygltf::BufferView& gltfBufferView = gltfModel.bufferViews.at(gltfAccessor.bufferView);
				const void* indices = gltfModel.buffers.at(gltfBufferView.buffer).data.data() + gltfBufferView.byteOffset + gltfAccessor.byteOffset;
				mesh.indices.resize(gltfAccessor.count);
				if (gltfAccessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT)
				{
					const uint32_t* indicesU32 = static_cast<const uint32_t*>(indices);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						mesh.indices.at(i) = indicesU32[i];
					}
				}
				else if (gltfAccessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
				{
					const uint16_t* indicesU16 = static_cast<const uint16_t*>(indices);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						mesh.indices.at(i) = indicesU16[i];
					}
				}
				else if (gltfAccessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE)
				{
					const uint8_t* indicesU8 = static_cast<const uint8_t*>(indices);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						mesh.indices.at(i) = indicesU8[i];
					}
				}
				else
				{
					_ASSERT_EXPR_A(false, "This accessor component type is not supported.");;
				}
			}

			// 頂点バッファ領域確保
			{
				std::map<std::string, int>::const_iterator gltfAttribute = gltfPrimitive.attributes.find("POSITION");
				_ASSERT_EXPR(gltfAttribute != gltfPrimitive.attributes.end(), "");
				const tinygltf::Accessor& gltfAccessor = gltfModel.accessors.at(gltfAttribute->second);
				mesh.vertices.resize(gltfAccessor.count);
			}
			if (gltfPrimitive.indices < 0)
			{
				mesh.indices.resize(mesh.vertices.size());
				for (size_t i = 0; i < mesh.indices.size(); ++i)
					mesh.indices[i] = static_cast<uint32_t>(i);
			}
			if (!BuildTriangleList(mesh.indices, primitiveMode, mesh.vertices.size()))
			{
				meshes.pop_back();
				continue;
			}

			std::vector<DirectX::XMUINT4> extraBoneIndices(mesh.vertices.size(), {0, 0, 0, 0});
			std::vector<Vector4> extraBoneWeights(mesh.vertices.size(), {0, 0, 0, 0});
			bool hasExtraBoneIndices = false;
			bool hasExtraBoneWeights = false;

			// 頂点バッファ
			for (std::map<std::string, int>::const_reference gltfAttribute : gltfPrimitive.attributes)
			{
				const tinygltf::Accessor& gltfAccessor = gltfModel.accessors.at(gltfAttribute.second);
				const tinygltf::BufferView& gltfBufferView = gltfModel.bufferViews.at(gltfAccessor.bufferView);
				void* vertexBuffer = gltfModel.buffers.at(gltfBufferView.buffer).data.data() + gltfBufferView.byteOffset + gltfAccessor.byteOffset;
				if (gltfAttribute.first == "POSITION")
				{
					const float* p = static_cast<const float*>(vertexBuffer);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						Vector3& position = mesh.vertices.at(i).position;
						position.x = p[0];
						position.y = p[1];
						position.z = p[2];
						p += 3;
					}
				}
				else if (gltfAttribute.first == "NORMAL")
				{
					const float* p = static_cast<const float*>(vertexBuffer);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						Vector3& normal = mesh.vertices.at(i).normal;
						normal.x = p[0];
						normal.y = p[1];
						normal.z = p[2];
						p += 3;
					}
				}
				else if (gltfAttribute.first == "TANGENT")
				{
					const float* p = static_cast<const float*>(vertexBuffer);
					for (size_t i = 0; i < gltfAccessor.count; ++i)
					{
						Vector4& tangent = mesh.vertices.at(i).tangent;
						tangent.x = p[0];
						tangent.y = p[1];
						tangent.z = p[2];
						tangent.w = p[3];
						p += 4;
					}
				}
				else if (gltfAttribute.first == "TEXCOORD_0")
				{
					switch (gltfAccessor.componentType)
					{
						case TINYGLTF_COMPONENT_TYPE_FLOAT:
						{
							const float* p = static_cast<const float*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector2& texcoord = mesh.vertices.at(i).texcoord;
								texcoord.x = p[0];
								texcoord.y = p[1];
								p += 2;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
						{
							const uint8_t* p = static_cast<const uint8_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector2& texcoord = mesh.vertices.at(i).texcoord;
								texcoord.x = p[0] / static_cast<float>(0xFF);
								texcoord.y = p[1] / static_cast<float>(0xFF);
								p += 2;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
						{
							const uint16_t* p = static_cast<const uint16_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector2& texcoord = mesh.vertices.at(i).texcoord;
								texcoord.x = p[0] / static_cast<float>(0xFFFF);
								texcoord.y = p[1] / static_cast<float>(0xFFFF);
								p += 2;
							}
							break;
						}
						default:
						{
							_ASSERT_EXPR(0, L"");
							continue;
						}
					}
				}
				else if (gltfAttribute.first == "JOINTS_0")
				{
					switch (gltfAccessor.componentType)
					{
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
						{
							const uint8_t* p = static_cast<const uint8_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								DirectX::XMUINT4& boneIndex = mesh.vertices.at(i).boneIndex;
								boneIndex.x = p[0];
								boneIndex.y = p[1];
								boneIndex.z = p[2];
								boneIndex.w = p[3];
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
						{
							const uint16_t* p = static_cast<const uint16_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								DirectX::XMUINT4& boneIndex = mesh.vertices.at(i).boneIndex;
								boneIndex.x = p[0];
								boneIndex.y = p[1];
								boneIndex.z = p[2];
								boneIndex.w = p[3];
								p += 4;
							}
							break;
						}
						default:
						{
							_ASSERT_EXPR(0, L"");
							continue;
						}
					}
				}
				else if (gltfAttribute.first == "JOINTS_1")
				{
					hasExtraBoneIndices = true;

					switch (gltfAccessor.componentType)
					{
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
						{
							const uint8_t* p = static_cast<const uint8_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								DirectX::XMUINT4& boneIndex = extraBoneIndices.at(i);
								boneIndex.x = p[0];
								boneIndex.y = p[1];
								boneIndex.z = p[2];
								boneIndex.w = p[3];
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
						{
							const uint16_t* p = static_cast<const uint16_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								DirectX::XMUINT4& boneIndex = extraBoneIndices.at(i);
								boneIndex.x = p[0];
								boneIndex.y = p[1];
								boneIndex.z = p[2];
								boneIndex.w = p[3];
								p += 4;
							}
							break;
						}
						default:
						{
							_ASSERT_EXPR(0, L"");
							continue;
						}
					}
				}
				else if (gltfAttribute.first == "WEIGHTS_0")
				{
					switch (gltfAccessor.componentType)
					{
						case TINYGLTF_COMPONENT_TYPE_FLOAT:
						{
							const float* p = static_cast<const float*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = mesh.vertices.at(i).boneWeight;
								boneWeights.x = p[0];
								boneWeights.y = p[1];
								boneWeights.z = p[2];
								boneWeights.w = p[3];
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
						{
							const uint8_t* p = static_cast<const uint8_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = mesh.vertices.at(i).boneWeight;
								boneWeights.x = p[0] / static_cast<float>(0xFF);
								boneWeights.y = p[1] / static_cast<float>(0xFF);
								boneWeights.z = p[2] / static_cast<float>(0xFF);
								boneWeights.w = p[3] / static_cast<float>(0xFF);
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
						{
							const uint16_t* p = static_cast<const uint16_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = mesh.vertices.at(i).boneWeight;
								boneWeights.x = p[0] / static_cast<float>(0xFFFF);
								boneWeights.y = p[1] / static_cast<float>(0xFFFF);
								boneWeights.z = p[2] / static_cast<float>(0xFFFF);
								boneWeights.w = p[3] / static_cast<float>(0xFFFF);
								p += 4;
							}
							break;
						}
						default:
						{
							_ASSERT_EXPR(0, L"");
							continue;
						}
					}
				}
				else if (gltfAttribute.first == "WEIGHTS_1")
				{
					hasExtraBoneWeights = true;

					switch (gltfAccessor.componentType)
					{
						case TINYGLTF_COMPONENT_TYPE_FLOAT:
						{
							const float* p = static_cast<const float*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = extraBoneWeights.at(i);
								boneWeights.x = p[0];
								boneWeights.y = p[1];
								boneWeights.z = p[2];
								boneWeights.w = p[3];
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
						{
							const uint8_t* p = static_cast<const uint8_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = extraBoneWeights.at(i);
								boneWeights.x = p[0] / static_cast<float>(0xFF);
								boneWeights.y = p[1] / static_cast<float>(0xFF);
								boneWeights.z = p[2] / static_cast<float>(0xFF);
								boneWeights.w = p[3] / static_cast<float>(0xFF);
								p += 4;
							}
							break;
						}
						case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
						{
							const uint16_t* p = static_cast<const uint16_t*>(vertexBuffer);
							for (size_t i = 0; i < gltfAccessor.count; ++i)
							{
								Vector4& boneWeights = extraBoneWeights.at(i);
								boneWeights.x = p[0] / static_cast<float>(0xFFFF);
								boneWeights.y = p[1] / static_cast<float>(0xFFFF);
								boneWeights.z = p[2] / static_cast<float>(0xFFFF);
								boneWeights.w = p[3] / static_cast<float>(0xFFFF);
								p += 4;
							}
							break;
						}
						default:
						{
							_ASSERT_EXPR(0, L"");
							continue;
						}
					}
				}
			}

			if (hasExtraBoneIndices && hasExtraBoneWeights)
			{
				for (size_t i = 0; i < mesh.vertices.size(); ++i)
				{
					PackTopBoneInfluences(
						mesh.vertices.at(i),
						extraBoneIndices.at(i),
						extraBoneWeights.at(i)
					);
				}
			}
			else
			{
				for (VMDLModel::Vertex& vertex : mesh.vertices)
				{
					NormalizeBoneWeights(vertex);
				}
			}

			// タンジェントがなかった場合は自力で計算
			if (gltfPrimitive.attributes.find("TANGENT") == gltfPrimitive.attributes.end() &&
				gltfPrimitive.attributes.find("POSITION") != gltfPrimitive.attributes.end() &&
				gltfPrimitive.attributes.find("TEXCOORD_0") != gltfPrimitive.attributes.end())
			{
				ComputeTangents(mesh.vertices, mesh.indices);
			}

			// 座標系変換
			ConvertMeshAxisSystem(mesh);
		}
	}

}

// マテリアルデータを読み込み
void GLTFImporter::LoadMaterials(MaterialList& materials, ID3D11Device* device)
{
	// ディレクトリパス取得
	std::filesystem::path dirpath(filepath.parent_path());

	for (const tinygltf::Material& gltfMaterial : gltfModel.materials)
	{
		VMDLModel::Material& material = materials.emplace_back();
		material.name = gltfMaterial.name;
		material.parameters.Get(PBRParameters::BaseColor).x = static_cast<float>(gltfMaterial.pbrMetallicRoughness.baseColorFactor.at(0));
		material.parameters.Get(PBRParameters::BaseColor).y = static_cast<float>(gltfMaterial.pbrMetallicRoughness.baseColorFactor.at(1));
		material.parameters.Get(PBRParameters::BaseColor).z = static_cast<float>(gltfMaterial.pbrMetallicRoughness.baseColorFactor.at(2));
		material.parameters.Get(PBRParameters::BaseColor).w = static_cast<float>(gltfMaterial.pbrMetallicRoughness.baseColorFactor.at(3));
		material.parameters.Get(PBRParameters::EmissiveColor).x = static_cast<float>(gltfMaterial.emissiveFactor.at(0));
		material.parameters.Get(PBRParameters::EmissiveColor).y = static_cast<float>(gltfMaterial.emissiveFactor.at(1));
		material.parameters.Get(PBRParameters::EmissiveColor).z = static_cast<float>(gltfMaterial.emissiveFactor.at(2));
		material.parameters.Get(PBRParameters::Metalness) = static_cast<float>(gltfMaterial.pbrMetallicRoughness.metallicFactor);
		material.parameters.Get(PBRParameters::Roughness) = static_cast<float>(gltfMaterial.pbrMetallicRoughness.roughnessFactor);
		material.parameters.Get(PBRParameters::OcclusionStrength) = static_cast<float>(gltfMaterial.occlusionTexture.strength);
		material.alphaCutoff = static_cast<float>(gltfMaterial.alphaCutoff);
		if (gltfMaterial.alphaMode == "BLEND")
		{
			material.alphaMode = VMDLModel::AlphaMode::Blend;
		}
		else if (gltfMaterial.alphaMode == "MASK")
		{
			material.alphaMode = VMDLModel::AlphaMode::Mask;
		}
		else
		{
			material.alphaMode = VMDLModel::AlphaMode::Opaque;
		}

		auto loadTexture = [&](int gltfTextureIndex, const char* textureType, std::string& textureFilename, ID3D11ShaderResourceView** srv)
		{
			if (gltfTextureIndex < 0) return;

			const tinygltf::Texture& gltfTexture = gltfModel.textures.at(gltfTextureIndex);
			const tinygltf::Image& gltfImage = gltfModel.images.at(gltfTexture.source);
			if (gltfImage.bufferView >= 0 || !gltfImage.image.empty())
			{
				if (device != nullptr)
				{
					if (gltfImage.bufferView >= 0)
					{
						const tinygltf::BufferView& gltfBufferView = gltfModel.bufferViews.at(gltfImage.bufferView);
						const tinygltf::Buffer& gltfBuffer = gltfModel.buffers.at(gltfBufferView.buffer);
						const byte* data = gltfBuffer.data.data() + gltfBufferView.byteOffset;
						Texture texture(device, data, gltfBufferView.byteLength);
						texture.GetShaderResourceView().CopyTo(srv);
					}
					else
					{
						if (gltfImage.as_is)
						{
							Texture texture(device, gltfImage.image.data(), gltfImage.image.size());
							texture.GetShaderResourceView().CopyTo(srv);
						}
						else
						{
							D3D11_TEXTURE2D_DESC desc = { 0 };
							desc.Width = gltfImage.width;
							desc.Height = gltfImage.height;
							desc.MipLevels = 1;
							desc.ArraySize = 1;
							desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
							desc.SampleDesc.Count = 1;
							desc.SampleDesc.Quality = 0;
							desc.Usage = D3D11_USAGE_DEFAULT;
							desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
							desc.CPUAccessFlags = 0;
							desc.MiscFlags = 0;
							D3D11_SUBRESOURCE_DATA data;
							::memset(&data, 0, sizeof(data));
							data.pSysMem = gltfImage.image.data();
							data.SysMemPitch = gltfImage.width * gltfImage.component * (gltfImage.bits / 8);

							try
							{
								Texture texture(device, desc, data);
								texture.GetShaderResourceView().CopyTo(srv);
							}
							catch (const std::exception&)
							{
								const auto error = ResourceManager::LoadEmbeddedResource(IDR_ERROR_TEXTURE);
								Texture texture(device, error.data(), error.size());
								texture.GetShaderResourceView().CopyTo(srv);
							}
						}
					}
				}
				else
				{
					// テクスチャファイルパス作成
					std::filesystem::path textureFilePath(gltfImage.uri);
					if (textureFilePath == "")
					{
						// テクスチャファイル名がなかった場合はマテリアル名とテクスチャタイプから作成
						std::string extension(std::filesystem::path(gltfImage.mimeType).filename().string());
						textureFilePath = material.name + "_" + textureType + "." + extension;
					}
					textureFilePath = "Textures" / textureFilePath.filename();

					// 埋め込みテクスチャを出力するディレクトリを確認
					std::filesystem::path outputDirPath(dirpath / textureFilePath.parent_path());
					if (!std::filesystem::exists(outputDirPath))
					{
						// なかったらディレクトリ作成
						std::filesystem::create_directories(outputDirPath);
					}
					// 出力ディレクトリに画像ファイルを保存
					std::filesystem::path outputFilePath(dirpath / textureFilePath);
					if (!std::filesystem::exists(outputFilePath))
					{
						if (gltfImage.bufferView >= 0)
						{
							const tinygltf::BufferView& gltfBufferView = gltfModel.bufferViews.at(gltfImage.bufferView);
							const tinygltf::Buffer& gltfBuffer = gltfModel.buffers.at(gltfBufferView.buffer);
							const byte* data = gltfBuffer.data.data() + gltfBufferView.byteOffset;

							std::ofstream os(outputFilePath.string().c_str(), std::ios::binary);
							os.write(reinterpret_cast<const char*>(data), gltfBufferView.byteLength);
						}
						else
						{
							// リニアな画像データは.pngで出力
							textureFilePath = textureFilePath.replace_extension(".png");
							stbi_write_png(
								outputFilePath.string().c_str(),
								static_cast<int>(gltfImage.width),
								static_cast<int>(gltfImage.height),
								static_cast<int>(sizeof(uint32_t)),
								gltfImage.image.data(), 0);
						}
					}
					// テクスチャファイルパスを格納
					textureFilename = textureFilePath.string();
				}
			}
			else
			{
				textureFilename = gltfImage.uri;
			}
		};
		loadTexture(gltfMaterial.pbrMetallicRoughness.baseColorTexture.index, "Base", material.baseTextureFileName, material.baseMap.GetAddressOf());
		loadTexture(gltfMaterial.normalTexture.index, "Normal", material.normalTextureFileName, material.normalMap.GetAddressOf());
		loadTexture(gltfMaterial.emissiveTexture.index, "Emissive", material.emissiveTextureFileName, material.emissiveMap.GetAddressOf());
		loadTexture(gltfMaterial.occlusionTexture.index, "Occlusion", material.occlusionTextureFileName, material.occlusionMap.GetAddressOf());
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> importedPbr;
		loadTexture(gltfMaterial.pbrMetallicRoughness.metallicRoughnessTexture.index, "MetallicRoughness",
			material.metalnessRoughnessTextureFileName, importedPbr.GetAddressOf());
		if (importedPbr)
		{
			Microsoft::WRL::ComPtr<ID3D11Resource> texture;
			Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
			importedPbr->GetResource(texture.GetAddressOf());
			device->GetImmediateContext(context.GetAddressOf());
			DirectX::ScratchImage image;
			DirectX::Blob bytes;
			if (FAILED(DirectX::CaptureTexture(device, context.Get(), texture.Get(), image)) ||
				FAILED(DirectX::SaveToDDSMemory(image.GetImages(), image.GetImageCount(), image.GetMetadata(), DirectX::DDS_FLAGS_NONE, bytes)))
				throw std::runtime_error("Could not capture the imported metallic/roughness texture.");
			const auto* begin = static_cast<const uint8_t*>(bytes.GetBufferPointer());
			material.metalnessRoughnessTextureDDS.assign(begin, begin + bytes.GetBufferSize());
		}
	}
}

// アニメーションデータを読み込み
void GLTFImporter::LoadAnimations(AnimationList& animations, const NodeList& nodes, float sampleRate)
{
	DirectX::XMVECTOR Epsilon = DirectX::XMVectorReplicate(0.00001f);

	for (const tinygltf::Animation& gltfAnimation : gltfModel.animations)
	{
		VMDLModel::Animation& animation = animations.emplace_back();
		animation.name = gltfAnimation.name;
		animation.nodeAnims.resize(nodes.size());
		animation.secondsLength = 0;

		float minTime = FLT_MAX;
		float maxTime = 0;
		for (const tinygltf::AnimationChannel& gltfAnimationChannel : gltfAnimation.channels)
		{
			// ノードアニメーションデータを読み取り開始
			VMDLModel::NodeAnim& nodeAnim = animation.nodeAnims.at(gltfAnimationChannel.target_node);
			const tinygltf::AnimationSampler& gltfAnimationSampler = gltfAnimation.samplers.at(gltfAnimationChannel.sampler);
			const tinygltf::Accessor& gltfInputAccessor = gltfModel.accessors.at(gltfAnimationSampler.input);
			const tinygltf::Accessor& gltfOutputAccessor = gltfModel.accessors.at(gltfAnimationSampler.output);
			const tinygltf::BufferView& gltfInputBufferView{ gltfModel.bufferViews.at(gltfInputAccessor.bufferView) };
			const tinygltf::BufferView& gltfOutputBufferView = gltfModel.bufferViews.at(gltfOutputAccessor.bufferView);

			const float* gltfKeyframeTimes = reinterpret_cast<const float*>(gltfModel.buffers.at(gltfInputBufferView.buffer).data.data() + gltfInputBufferView.byteOffset + gltfInputAccessor.byteOffset);
			minTime = std::min(minTime, gltfKeyframeTimes[0]);
			maxTime = std::max(maxTime, gltfKeyframeTimes[gltfInputAccessor.count - 1]);

			if (gltfAnimationChannel.target_path == "scale")
			{
				// キーフレームデータ取得
				const DirectX::XMFLOAT3* gltfKeyframeValues = reinterpret_cast<const DirectX::XMFLOAT3*>(gltfModel.buffers.at(gltfOutputBufferView.buffer).data.data() + gltfOutputBufferView.byteOffset + gltfOutputAccessor.byteOffset);
				for (int i = 0; i < gltfInputAccessor.count; ++i)
				{
					VMDLModel::VectorKeyframe& keyframe = nodeAnim.scaleKeyframes.emplace_back();
					keyframe.seconds = gltfKeyframeTimes[i];
					keyframe.value = gltfKeyframeValues[i];
				}
				// キーフレームの値が全て同じなら最初のキーフレーム以外省く
				bool result = true;
				Vector3 A = nodeAnim.scaleKeyframes.at(0).value;
				for (size_t i = 1; i < nodeAnim.scaleKeyframes.size(); ++i)
				{
					Vector3 B = nodeAnim.scaleKeyframes.at(i).value;
					if (!DirectX::XMVector3NearEqual(A, B, Epsilon))
					{
						result = false;
						break;
					}
				}
				if (result)
				{
					nodeAnim.scaleKeyframes.resize(1);
				}
			}
			else if (gltfAnimationChannel.target_path == "rotation")
			{
				// キーフレームデータ取得
				const DirectX::XMFLOAT4* gltfKeyframeValues = reinterpret_cast<const DirectX::XMFLOAT4*>(gltfModel.buffers.at(gltfOutputBufferView.buffer).data.data() + gltfOutputBufferView.byteOffset + gltfOutputAccessor.byteOffset);
				for (int i = 0; i < gltfInputAccessor.count; ++i)
				{
					VMDLModel::QuaternionKeyframe& keyframe = nodeAnim.rotationKeyframes.emplace_back();
					keyframe.seconds = gltfKeyframeTimes[i];
					keyframe.value = gltfKeyframeValues[i];
				}
				if (nodeAnim.rotationKeyframes.empty()) continue;

				// キーフレームの値が全て同じなら最初のキーフレーム以外省く
				bool result = true;
				Quaternion A = nodeAnim.rotationKeyframes.at(0).value;
				for (size_t i = 1; i < nodeAnim.rotationKeyframes.size(); ++i)
				{
					Quaternion B = nodeAnim.rotationKeyframes.at(i).value;
					if (!DirectX::XMVector4NearEqual(A, B, Epsilon))
					{
						result = false;
						break;
					}
				}
				if (result)
				{
					nodeAnim.rotationKeyframes.resize(1);
				}
			}
			else if (gltfAnimationChannel.target_path == "translation")
			{
				// キーフレームデータ取得
				const DirectX::XMFLOAT3* gltfKeyframeValues = reinterpret_cast<const DirectX::XMFLOAT3*>(gltfModel.buffers.at(gltfOutputBufferView.buffer).data.data() + gltfOutputBufferView.byteOffset + gltfOutputAccessor.byteOffset);
				for (int i = 0; i < gltfInputAccessor.count; ++i)
				{
					VMDLModel::VectorKeyframe& keyframe = nodeAnim.positionKeyframes.emplace_back();
					keyframe.seconds = gltfKeyframeTimes[i];
					keyframe.value = gltfKeyframeValues[i];
				}

				// キーフレームの値が全て同じなら最初のキーフレーム以外省く
				bool result = true;
				Vector3 A = nodeAnim.positionKeyframes.at(0).value;
				for (size_t i = 1; i < nodeAnim.positionKeyframes.size(); ++i)
				{
					Vector3 B = nodeAnim.positionKeyframes.at(i).value;
					if (!DirectX::XMVector3NearEqual(A, B, Epsilon))
					{
						result = false;
						break;
					}
				}
				if (result)
				{
					nodeAnim.positionKeyframes.resize(1);
				}
			}
		}

		// 先頭キーフレームの時間が0じゃない場合があるので調整する
		for (VMDLModel::NodeAnim& nodeAnim : animation.nodeAnims)
		{
			for (VMDLModel::VectorKeyframe& keyframe : nodeAnim.positionKeyframes)
			{
				keyframe.seconds -= minTime;
			}
			for (VMDLModel::QuaternionKeyframe& keyframe : nodeAnim.rotationKeyframes)
			{
				keyframe.seconds -= minTime;
			}
			for (VMDLModel::VectorKeyframe& keyframe : nodeAnim.scaleKeyframes)
			{
				keyframe.seconds -= minTime;
			}
		}
		// アニメーション再生時間
		animation.secondsLength = maxTime - minTime;

		// 座標系変換
		ConvertAnimationAxisSystem(animation);

		// アニメーションがなかったノードに対して初期姿勢のキーフレームを追加する
		for (size_t nodeIndex = 0; nodeIndex < animation.nodeAnims.size(); ++nodeIndex)
		{
			const VMDLModel::Node& node = nodes.at(nodeIndex);
			VMDLModel::NodeAnim& nodeAnim = animation.nodeAnims.at(nodeIndex);
			// 移動
			if (nodeAnim.positionKeyframes.size() == 0)
			{
				VMDLModel::VectorKeyframe& keyframe = nodeAnim.positionKeyframes.emplace_back();
				keyframe.seconds = 0.0f;
				keyframe.value = node.position;
			}
			if (nodeAnim.positionKeyframes.size() == 1)
			{
				VMDLModel::VectorKeyframe& keyframe = nodeAnim.positionKeyframes.emplace_back();
				keyframe.seconds = animation.secondsLength;
				keyframe.value = nodeAnim.positionKeyframes.at(0).value;
			}
			// 回転
			if (nodeAnim.rotationKeyframes.size() == 0)
			{
				VMDLModel::QuaternionKeyframe& keyframe = nodeAnim.rotationKeyframes.emplace_back();
				keyframe.seconds = 0.0f;
				keyframe.value = node.rotation;
			}
			if (nodeAnim.rotationKeyframes.size() == 1)
			{
				VMDLModel::QuaternionKeyframe& keyframe = nodeAnim.rotationKeyframes.emplace_back();
				keyframe.seconds = animation.secondsLength;
				keyframe.value = nodeAnim.rotationKeyframes.at(0).value;
			}
			// スケール
			if (nodeAnim.scaleKeyframes.size() == 0)
			{
				VMDLModel::VectorKeyframe& keyframe = nodeAnim.scaleKeyframes.emplace_back();
				keyframe.seconds = 0.0f;
				keyframe.value = node.scale;
			}
			if (nodeAnim.scaleKeyframes.size() == 1)
			{
				VMDLModel::VectorKeyframe& keyframe = nodeAnim.scaleKeyframes.emplace_back();
				keyframe.seconds = animation.secondsLength;
				keyframe.value = nodeAnim.scaleKeyframes.at(0).value;
			}
		}
	}
}

void GLTFImporter::LoadLights(LightManager& lightData, const NodeList& nodes)
{
	// KHR_lights_punctual がなければスキップ
	if (gltfModel.lights.empty()) return;

	// ノードのglobalTransformを計算する
	std::vector<Matrix> globalTransforms(nodes.size());
	for (int i = 0; i < (int)nodes.size(); ++i)
	{
		Matrix local = Matrix::CreateScale(nodes[i].scale)
			* Matrix::CreateFromQuaternion(nodes[i].rotation)
			* Matrix::CreateTranslation(nodes[i].position);

		if (nodes[i].parentIndex >= 0)
			globalTransforms[i] = local * globalTransforms[nodes[i].parentIndex];
		else
			globalTransforms[i] = local;
	}

	// 初期にやってたglbに埋まってるライトの情報出すやつ。
	// ステージ変えたからほぼいらないけど一応残す
	#if 0
	for (auto& l : gltfModel.lights)
	{
		const std::string output = "light: " + l.name + " type: " + l.type +
			" intensity: " + std::to_string(l.intensity) + "\n";
		Log(output.c_str());
	}
	#endif

	bool importedDirectional = false;
	for (int nodeIdx = 0; nodeIdx < (int)gltfModel.nodes.size(); ++nodeIdx)
	{
		const tinygltf::Node& gltfNode = gltfModel.nodes[nodeIdx];
		auto extIt = gltfNode.extensions.find("KHR_lights_punctual");
		if (extIt == gltfNode.extensions.end()) continue;

		int lightIdx = extIt->second.Get("light").GetNumberAsInt();
		const tinygltf::Light& l = gltfModel.lights[lightIdx];

		// ノードのワールド座標・向きを取得
		Vector3 position = {globalTransforms[nodeIdx]._41,
							 globalTransforms[nodeIdx]._42,
							 globalTransforms[nodeIdx]._43};
		// GLTFのライトはZ-方向を向くので、globalTransformの-Z軸が向き
		Vector3 direction = {-globalTransforms[nodeIdx]._31,
							  -globalTransforms[nodeIdx]._32,
							  -globalTransforms[nodeIdx]._33};

		// intensityはKHR_lights_punctual準拠のカンデラ値。
		// 適当なスケールで正規化（環境に合わせて調整）
		Color color = {
					static_cast<float>(l.color[0]),
					static_cast<float>(l.color[1]),
					static_cast<float>(l.color[2]),
					1.0f
		};
		const float intensity = static_cast<float>(l.intensity) * 0.01f;
		float range = (l.range > 0.0) ? static_cast<float>(l.range) : 10.0f;

		if (l.type == "point")
		{
			auto* addedLight = lightData.AddPointLight();
			if (!addedLight) continue;
			auto& light = *addedLight;
			light.SetName(l.name);
			light.transform.position = position;
			light.SetColor(color);
			light.SetIntensity(intensity);
			light.SetRange(range);
		}
		else if (l.type == "spot")
		{
			auto* addedLight = lightData.AddSpotLight();
			if (!addedLight) continue;
			auto& light = *addedLight;
			light.SetName(l.name);
			light.transform.position = position;
			light.transform.SetDirection(direction);
			light.SetColor(color);
			light.SetIntensity(intensity);
			light.SetRange(range);
			light.SetInnerConeAngle(static_cast<float>(l.spot.innerConeAngle));
			light.SetOuterConeAngle(static_cast<float>(l.spot.outerConeAngle));
		}
		else if (l.type == "directional")
		{
			auto* addedLight = importedDirectional ? lightData.AddDirectionalLight() : &lightData.GetDirectionalLight();
			importedDirectional = true;
			if (!addedLight) continue;
			auto& light = *addedLight;

			light.SetName(l.name);
			light.transform.SetDirection(direction);
			light.SetColor(color);
			light.SetIntensity(intensity);
		}
	}
}

// 座標系変換
void GLTFImporter::ConvertPositionAxisSystem(Vector3& v)
{
	v.x = -v.x;
}

void GLTFImporter::ConvertPositionAxisSystem(Vector4& v)
{
	v.x = -v.x;
}

void GLTFImporter::ConvertRotationAxisSystem(Quaternion& q)
{
	q.x = -q.x;
	q.w = -q.w;
}

void GLTFImporter::ConvertMatrixAxisSystem(DirectX::XMFLOAT4X4& m)
{
	m._12 = -m._12;
	m._13 = -m._13;
	m._21 = -m._21;
	m._31 = -m._31;
	m._41 = -m._41;
}

void GLTFImporter::ConvertNodeAxisSystem(VMDLModel::Node& node)
{
	ConvertPositionAxisSystem(node.position);
	ConvertRotationAxisSystem(node.rotation);
}

void GLTFImporter::ConvertMeshAxisSystem(VMDLModel::Mesh& mesh)
{
	for (VMDLModel::Vertex& v : mesh.vertices)
	{
		ConvertPositionAxisSystem(v.position);
		ConvertPositionAxisSystem(v.normal);
		ConvertPositionAxisSystem(v.tangent);
	}

	for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
	{
		uint32_t* p = &mesh.indices.at(i);
		uint32_t temp = p[1];
		p[1] = p[2];
		p[2] = temp;
	}

	for (VMDLModel::Bone& bone : mesh.bones)
	{
		ConvertMatrixAxisSystem(bone.offsetTransform);
	}
}

void GLTFImporter::ConvertAnimationAxisSystem(VMDLModel::Animation& animation)
{
	for (VMDLModel::NodeAnim& nodeAnim : animation.nodeAnims)
	{
		for (VMDLModel::VectorKeyframe& keyframe : nodeAnim.positionKeyframes)
		{
			ConvertPositionAxisSystem(keyframe.value);
		}
		for (VMDLModel::QuaternionKeyframe& keyframe : nodeAnim.rotationKeyframes)
		{
			ConvertRotationAxisSystem(keyframe.value);
		}
	}
}

// タンジェント計算
void GLTFImporter::ComputeTangents(std::vector<VMDLModel::Vertex>& vertices, const std::vector<uint32_t>& indices)
{
	size_t vertexCount = vertices.size();
	if (vertexCount == 0) return;
	std::unique_ptr<DirectX::XMFLOAT3[]> tan1 = std::make_unique<DirectX::XMFLOAT3[]>(vertexCount);
	std::unique_ptr<DirectX::XMFLOAT3[]> tan2 = std::make_unique<DirectX::XMFLOAT3[]>(vertexCount);

	for (size_t i = 0; i + 2 < indices.size(); i += 3)
	{
		const uint32_t i1 = indices[i + 0];
		const uint32_t i2 = indices[i + 1];
		const uint32_t i3 = indices[i + 2];
		if (i1 >= vertexCount || i2 >= vertexCount || i3 >= vertexCount) continue;

		const VMDLModel::Vertex& v1 = vertices[i1];
		const VMDLModel::Vertex& v2 = vertices[i2];
		const VMDLModel::Vertex& v3 = vertices[i3];

		const float x1 = v2.position.x - v1.position.x;
		const float x2 = v3.position.x - v1.position.x;
		const float y1 = v2.position.y - v1.position.y;
		const float y2 = v3.position.y - v1.position.y;
		const float z1 = v2.position.z - v1.position.z;
		const float z2 = v3.position.z - v1.position.z;
		const float s1 = v2.texcoord.x - v1.texcoord.x;
		const float s2 = v3.texcoord.x - v1.texcoord.x;
		const float t1 = v2.texcoord.y - v1.texcoord.y;
		const float t2 = v3.texcoord.y - v1.texcoord.y;
		const float denominator = s1 * t2 - s2 * t1;
		if (std::abs(denominator) <= 0.000001f) continue;
		const float r = 1.0f / denominator;
		const DirectX::XMFLOAT3 sdir = { (t2 * x1 - t1 * x2) * r, (t2 * y1 - t1 * y2) * r, (t2 * z1 - t1 * z2) * r };
		const DirectX::XMFLOAT3 tdir = { (s1 * x2 - s2 * x1) * r, (s1 * y2 - s2 * y1) * r, (s1 * z2 - s2 * z1) * r };
		tan1[i1] = { tan1[i1].x + sdir.x, tan1[i1].y + sdir.y, tan1[i1].z + sdir.z };
		tan1[i2] = { tan1[i2].x + sdir.x, tan1[i2].y + sdir.y, tan1[i2].z + sdir.z };
		tan1[i3] = { tan1[i3].x + sdir.x, tan1[i3].y + sdir.y, tan1[i3].z + sdir.z };
		tan2[i1] = { tan2[i1].x + tdir.x, tan2[i1].y + tdir.y, tan2[i1].z + tdir.z };
		tan2[i2] = { tan2[i2].x + tdir.x, tan2[i2].y + tdir.y, tan2[i2].z + tdir.z };
		tan2[i3] = { tan2[i3].x + tdir.x, tan2[i3].y + tdir.y, tan2[i3].z + tdir.z };
	}

	for (size_t i = 0; i < vertexCount; ++i)
	{
		VMDLModel::Vertex& v = vertices[i];

		Vector3 N = v.normal;
		Vector3 T1 = tan1[i];

		// Gram-Schmidt orthogonalize        
		Vector3 T = T1 - (N * N.Dot(T1));
		if (T.LengthSquared() <= 0.000001f)
		{
			v.tangent = {1, 0, 0, 1};
			continue;
		}
		T.Normalize();

		// Calculate handedness        
		DirectX::XMVECTOR T2 = DirectX::XMLoadFloat3(&tan2[i]);
		float handedness = N.Cross(T1).Dot(T2) < 0.0f ? -1.0f : 1.0f;
		v.tangent = DirectX::XMVectorSetW(T, handedness);
	}
}
