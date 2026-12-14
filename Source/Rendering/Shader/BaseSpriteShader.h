#pragma once
#include <memory>
#include <Dx11Kit/Dx11Kit.h>
#include <d3d11.h>
#include <wrl.h>

#include "Shader.h"

class BaseSpriteShader : public SpriteShader
{
public:
	BaseSpriteShader(ID3D11Device* device);
	~BaseSpriteShader() {}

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
	struct CbBase
	{
		Color color;
		float decodeSrgb;
		float padding[3];
	};

	std::unique_ptr<Gpu::ConstantBuffer> constantBuffer;
};
