#pragma once
#include <memory>
#include <Dx11Kit/Dx11Kit.h>

#include "Shader.h"

class DissolveSpriteShader : public SpriteShader
{
public:
	DissolveSpriteShader(ID3D11Device* device);
	void Begin(const RenderContext& rc) override;
	void Update(const RenderContext& rc, ID3D11ShaderResourceView* srv,
		Vector2 textureSize, const Color& color, bool decodeSrgb, const SpriteRenderParams* params) override;
	void End(const RenderContext& rc) override;

private:
	struct CbDissolve
	{
		Color color;
		float amount;
		float maskScale;
		float softness;
		float decodeSrgb;
		float useTextureAlpha;
		Vector3 padding;
	};
	std::unique_ptr<Gpu::ConstantBuffer> constantBuffer;
};
