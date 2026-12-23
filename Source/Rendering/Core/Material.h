#pragma once

#include <memory>
#include <string>

#include "MaterialMap.h"
#include "ModelShaderId.h"

struct ShaderProgram;

enum class AlphaMode
{
	Opaque,
	Mask,
	Blend
};

struct Material
{
	std::shared_ptr<ShaderProgram> shader;
	std::string name;
	std::string shaderPath;
	std::string assetPath;
	std::string editorError;
	ModelShaderId shaderId = ModelShaderId::PBR;
	MaterialMap parameters;

	float alphaCutoff = 0.5f;
	AlphaMode alphaMode = AlphaMode::Opaque;

	bool DrawGUI(const char* domain = nullptr);

	template <class Archive> void serialize(Archive& archive);
};

