#pragma once

#include "MaterialMap.h"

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
	MaterialMap parameters;

	float alphaCutoff = 0.5f;
	AlphaMode alphaMode = AlphaMode::Opaque;

	bool DrawGUI(const char* domain = nullptr);

	template <class Archive> void serialize(Archive& archive);
};

