#pragma once

#include "Core/Foundation/Property.h"

#include <map>

#include "Material.h"
#include "Rendering/Shader/ShaderReflection.h"

class MaterialManager
{
public:
	static MaterialManager& Instance()
	{
		static MaterialManager instance;
		return instance;
	}

	void Initialize();

	// シェーダー
	std::shared_ptr<ShaderProgram> FindShader(const std::string& path) const;

	// マテリアルのパラメーター
	void InitializeMaterial(Material& material) const;
	size_t RemoveInvalidParameters(Material& material) const;

	// .vmat
	std::shared_ptr<Material> Load(const std::string& path);
	void Save(Material& material, const std::string& path);

	// 共通定数バッファ
	void SetCommonBuffer(uint32_t slot, const void* data, size_t size);
	std::optional<MaterialMap::Value> ReadCommonParameter(const ShaderReflection::Parameter& parameter) const;

	GETTER(shaders)
	GETTER(materials)
	GETTER(errors)
	GETTER(sharedBuffers)

private:
	MaterialManager() = default;

	void LoadShaders(const std::filesystem::path& shaderRoot);
	void LinkPipelines();
	void CollectSharedBuffers();
	void LoadMaterials(const std::filesystem::path& materialRoot);
	void Report(const std::string& message);

	// 読み込んだもの
	std::map<std::string, std::shared_ptr<ShaderProgram>> shaders;
	std::map<std::string, std::shared_ptr<Material>> materials;
	std::vector<std::string> errors;

	// 共通定数バッファ
	std::vector<ShaderReflection::ConstantBuffer> sharedBuffers;
	std::map<uint32_t, std::vector<uint8_t>> commonBuffers;
	mutable std::mutex commonMutex;
};
