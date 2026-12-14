#pragma once
#include <memory>
#include <Dx11Kit/Dx11Kit.h>
#include <d3d11.h>
#include <wrl.h>

#include "Shader.h"

class WaveSpriteShader : public SpriteShader
{
public:
	WaveSpriteShader(ID3D11Device* device);

	void Begin(const RenderContext& rc) override;
	void Update(
		const RenderContext& rc,
		ID3D11ShaderResourceView* srv,
		Vector2 textureSize,
		const Color& color,
		bool decodeSrgb,
		const SpriteRenderParams* params) override;
	void End(const RenderContext& rc) override;

private:
	struct CbWave
	{
		Color color;
		float waveSpeed;
		float frequency;
		float minAlpha;
		float decodeSrgb;
	};

	std::unique_ptr<Gpu::ConstantBuffer> constantBuffer;
};
