#pragma once

#include "Core/Foundation/Property.h"

#include <map>
#include <mutex>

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
	std::shared_ptr<ShaderProgram> FindShader(const std::string& path) const;
	GETTER(shaders)
	GETTER(materials)
	GETTER(errors)
	GETTER(sharedBuffers)
	void InitializeMaterial(Material& material) const;
	void MigrateParameters(MaterialMap& parameters, const std::string& shaderPath) const;
	size_t RemoveInvalidParameters(Material& material) const;
	std::shared_ptr<Material> Load(const std::string& path);
	void Save(Material& material, const std::string& path);

	void SetCommonBuffer(uint32_t slot, const void* data, size_t size);
	std::optional<MaterialMap::Value> ReadCommonParameter(const ShaderReflection::Parameter& parameter) const;

private:
	MaterialManager() = default;
	std::map<std::string, std::shared_ptr<ShaderProgram>> shaders;
	std::map<std::string, std::shared_ptr<Material>> materials;
	std::vector<std::string> errors;
	std::vector<ShaderReflection::ConstantBuffer> sharedBuffers;
	mutable std::mutex commonMutex;
	std::map<uint32_t, std::vector<uint8_t>> commonBuffers;
};
