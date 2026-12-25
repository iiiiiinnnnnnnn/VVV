#pragma once

#include "Core/Foundation/Property.h"

// MipmapつきDDSキャッシュを自動生成して読み込むテクスチャ
class MipmapTexture
{
public:
	MipmapTexture() = default;
	MipmapTexture(const char* filename);

	bool Load(const char* filename);

	GETTER(shaderResourceView)
	GETTER(texture2dDesc)
	GETTER(sourceFilePath)
	GETTER(loadedFilePath)

private:
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView;
	D3D11_TEXTURE2D_DESC texture2dDesc{};
	std::string sourceFilePath;
	std::string loadedFilePath;
};
