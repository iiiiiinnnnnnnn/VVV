#include "Resource/ResourceManager.h"
#include <Dx11Kit/Dx11Kit.h>
#include "Rendering/Core/Graphics.h"
#include "BaseSpriteShader.h"

BaseSpriteShader::BaseSpriteShader(ID3D11Device* device)
{
	// 頂点シェーダー
	vertexShader = std::make_unique<Gpu::VertexShader>(device, ResourceManager::Instance().ResolveShaderPath("Resources/Shader/BaseSpriteVS.cso").c_str(),
		SpriteShader::InputLayout);

	// ピクセルシェーダー
	pixelShader = std::make_unique<Gpu::PixelShader>(device, ResourceManager::Instance().ResolveShaderPath("Resources/Shader/BaseSpritePS.cso").c_str());

	// 定数バッファ
	constantBuffer = std::make_unique<Gpu::ConstantBuffer>(device, sizeof(CbBase));
}

void BaseSpriteShader::Begin(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	vertexShader->Bind(dc);
	pixelShader->Bind(dc);
	rc.graphics->LinearClampSamplerState->BindPS(dc, 0);
}

void BaseSpriteShader::Update(
	const RenderContext& rc,
	ID3D11ShaderResourceView* srv,
	Vector2 textureSize,
	const Color& color,
	bool decodeSrgb,
	const SpriteRenderParams* params)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	CbBase cb{};
	cb.color = color;
	cb.decodeSrgb = decodeSrgb;

	//	定数バッファを設定
	constantBuffer->Update(dc, &cb);

	// 定数バッファ設定
	constantBuffer->BindPS(dc, 1);

	Gpu::PixelShader::SetShaderResources(dc, 0, srv);
}

void BaseSpriteShader::End(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	Gpu::VertexShader::Unbind(dc);
	Gpu::PixelShader::Unbind(dc);
	Gpu::VertexShader::UnbindInputLayout(dc);

	Gpu::PixelShader::UnbindShaderResources(dc, 0);
	Gpu::SamplerState::UnbindPS(dc, 0);
}
