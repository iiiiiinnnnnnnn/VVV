#include "SpriteRenderer.h"

#include <ProfileKit/ProfileKit.h>

#include "Rendering/Core/Graphics.h"
#include "Rendering/Core/MaterialManager.h"

SpriteRenderer::SpriteRenderer(ID3D11Device* device)
{
	D3D11_BUFFER_DESC description{};
	description.ByteWidth = sizeof(SpriteVertex) * 4;
	description.Usage = D3D11_USAGE_DYNAMIC;
	description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	vertexBuffer = std::make_unique<Gpu::VertexBuffer>(device, description, nullptr);
}

namespace
{
	float WidgetMaterialFloat(const Material& material, const char* name, float fallback)
	{
		if (const auto* value = material.parameters.Find<float>(name)) return *value;

		if (material.shader)
			if (const auto* value = material.shader->defaults.Find<float>(name)) return *value;
		return fallback;
	}

	MaterialMap WidgetDrawParameters(const Material& material, const WidgetRenderParams* params, ID3D11ShaderResourceView* source,
	                                        Vector2 textureSize, const Color& tint, bool decodeSrgb)
	{
		MaterialMap result;
		Color color = Color(1, 1, 1, 1);
		if (const auto* value = material.parameters.Find<Color>("color")) color = *value;
		else if (const auto* value = material.parameters.Find<Vector4>("color")) color = Color(value->x, value->y, value->z, value->w);
		result.Set("color", color * tint);
		result.Set("decodeSrgb", decodeSrgb ? 1.0f : 0.0f);
		result.Set("textureSize", textureSize);
		result.Set("texcel", Vector2(textureSize.x > 0 ? 1.0f / textureSize.x : 0, textureSize.y > 0 ? 1.0f / textureSize.y : 0));
		MaterialTexture texture;
		texture.view = source;
		texture.assigned = source != nullptr;
		result.Set("widgetTexture", texture);
		if (params)
		{
			result.Set("waveSpeed", params->wave.speed);
			result.Set("frequency", params->wave.frequency);
			result.Set("minAlpha", std::clamp(params->wave.minAlpha, 0.0f, 1.0f));
			result.Set("center", params->vignette.center);
			result.Set("intensity", params->vignette.intensity);
			result.Set("smoothness", params->vignette.smoothness);
			result.Set("rounded", params->vignette.rounded ? 1.0f : 0.0f);
			result.Set("roundness", params->vignette.roundness);
			result.Set("useTextureAlpha", params->dissolve.useTextureAlpha ? 1.0f : 0.0f);
			result.Set("amount", params->dissolve.mask ? std::clamp(params->dissolve.amount, 0.0f, 1.0f) : 0.0f);
			result.Set("maskScale", std::clamp(params->dissolve.maskScale, 0.01f, 10.0f));
			result.Set("softness", std::clamp(params->dissolve.softness, 0.0f, 0.5f));
			result.Set("maskTexture", params->dissolve.mask);
		}
		if (material.shader && material.shader->parameterProvider == "GaussianKernel")
		{
			int kernel = std::clamp(static_cast<int>(WidgetMaterialFloat(material, "kernel_size", 5)), 1, 25);
			if (!(kernel % 2)) ++kernel;
			const float sigma = std::max(WidgetMaterialFloat(material, "sigma", 20), 0.0001f);
			std::vector<Vector4> weights;

			float sum = 0;
			for (int y = -kernel / 2; y <= kernel / 2; ++y)
				for (int x = -kernel / 2; x <= kernel / 2; ++x)
				{
					const float weight = std::exp(-static_cast<float>(x * x + y * y) / (2 * sigma * sigma));
					weights.emplace_back(static_cast<float>(x), static_cast<float>(y), weight, 0);
					sum += weight;
				}
			result.Set("kernel_size", static_cast<float>(kernel));
			for (size_t i = 0; i < weights.size(); ++i)
			{
				weights[i].z /= sum;
				result.Set("weights[" + std::to_string(i) + "]", weights[i]);
			}
		}
		return result;
	}
}

// 頂点計算（Texture版）
SpriteRenderer::DrawInfo SpriteRenderer::BuildDrawInfo(WidgetShaderId shaderId, std::shared_ptr<Texture> texture, Vector3 dxyz, Vector2 dwh,
                                                       Vector2 sxy, Vector2 swh, float angle, const Color& color,
                                                       const WidgetRenderParams* params)
{
	DrawInfo info = BuildDrawInfo(shaderId, texture->Get_shaderResourceView().Get(),
	                              {static_cast<float>(texture->Get_width()), static_cast<float>(texture->Get_height())}, dxyz, dwh, sxy, swh,
	                              angle, color, params);
	// 描画結果を表示する場合は、通常の UNORM でも画像用の sRGB 変換を掛けない
	if (texture->Get_texture2dDesc().BindFlags & D3D11_BIND_RENDER_TARGET) info.decodeSrgb = false;
	return info;
}

SpriteRenderer::DrawInfo SpriteRenderer::BuildDrawInfo(WidgetShaderId shaderId, ID3D11ShaderResourceView* srv, Vector2 textureSize,
                                                       Vector3 dxyz, Vector2 dwh, Vector2 sxy, Vector2 swh, float angle, const Color& color,
                                                       const WidgetRenderParams* params)
{
	DrawInfo info = {};
	info.shaderId = shaderId;
	info.srv = srv;
	if (srv)
	{
		D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
		srv->GetDesc(&desc);
		// sRGB ビューは GPU が変換済み。浮動小数点の描画結果もリニアなので変換しない
		info.decodeSrgb = DirectX::MakeSRGB(desc.Format) != desc.Format;
	}
	info.textureSize = textureSize;
	info.color = color;
	info.params = params;

	// 頂点座標（スクリーン空間）
	DirectX::XMFLOAT2 positions[4] = {
	    {dxyz.x, dxyz.y},                 // 左上
	    {dxyz.x + dwh.x, dxyz.y},         // 右上
	    {dxyz.x, dxyz.y + dwh.y},         // 左下
	    {dxyz.x + dwh.x, dxyz.y + dwh.y}, // 右下
	};

	// テクスチャ座標（UV）
	DirectX::XMFLOAT2 texcoords[4] = {
	    {sxy.x, sxy.y},
	    {sxy.x + swh.x, sxy.y},
	    {sxy.x, sxy.y + swh.y},
	    {sxy.x + swh.x, sxy.y + swh.y},
	};

	// 中心を原点に移動して回転
	float mx = dxyz.x + dwh.x * 0.5f;
	float my = dxyz.y + dwh.y * 0.5f;
	for (auto& p : positions)
	{
		p.x -= mx;
		p.y -= my;
	}

	float theta = DirectX::XMConvertToRadians(angle);
	float c = cosf(theta), s = sinf(theta);
	for (auto& p : positions)
	{
		DirectX::XMFLOAT2 tmp = p;
		p.x = c * tmp.x - s * tmp.y;
		p.y = s * tmp.x + c * tmp.y;
	}

	for (auto& p : positions)
	{
		p.x += mx;
		p.y += my;
	}

	// スクリーン座標のまま保存（NDC 変換は Render() 時にビューポートを使って行う）
	for (int i = 0; i < 4; ++i)
	{
		info.vertices[i].alpha = alpha;
		info.vertices[i].position = Vector3::Transform(Vector3(positions[i].x, positions[i].y, dxyz.z), transform);
		info.vertices[i].texcoord = {texcoords[i].x / textureSize.x, texcoords[i].y / textureSize.y};
	}

	return info;
}

void SpriteRenderer::Draw(WidgetShaderId shaderId, std::shared_ptr<Texture> texture, Vector3 dxyz, Vector2 size, Vector2 sxy, Vector2 swh,
                          float angle, const Color& color, const WidgetRenderParams* params)
{
	if (!texture) return;

	drawCalls.push_back(BuildDrawInfo(shaderId, texture, dxyz, size, sxy, swh, angle, color, params));
}

void SpriteRenderer::Draw(std::shared_ptr<const Material> material, std::shared_ptr<Texture> texture, Vector3 position, Vector2 size,
                          Vector2 sourcePosition, Vector2 sourceSize, float angle, const Color& color, const WidgetRenderParams* params)
{
	if (!material || !texture) return;

	auto info = BuildDrawInfo(WidgetShaderId::Base, texture, position, size, sourcePosition, sourceSize, angle, color, params);
	info.material = std::move(material);
	drawCalls.push_back(std::move(info));
}

void SpriteRenderer::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();
	if (drawCalls.empty()) return;

	auto& manager = MaterialManager::Instance();
	auto* context = rc.deviceContext;
	rc.graphics->BindCommonSamplers(context);

	const auto viewport = RenderOutput::GetViewport(context);
	if (viewport.Width <= 0 || viewport.Height <= 0)
	{
		drawCalls.clear();

		return;
	}
	rc.graphics->TransparentBlendState->Bind(context);
	rc.graphics->DepthDisabledState->Bind(context);
	rc.graphics->SolidRasterizerState->Bind(context);
	vertexBuffer->Bind(context, sizeof(SpriteVertex), 0, 0);
	Gpu::VertexBuffer::SetTopology(context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	static constexpr const char* paths[] = {"BaseWidgetPS.cso", "GaussianFilteringPS.cso", "VignettePS.cso", "DissolveWidgetPS.cso",
	                                        "WavePS.cso"};
	for (const auto& call : drawCalls)
	{
		const Material* material = call.material.get();
		if (!material)
		{
			const size_t index = static_cast<size_t>(call.shaderId);
			if (index >= legacyMaterials.size()) continue;
			if (!legacyMaterials[index])
			{
				legacyMaterials[index] = std::make_shared<Material>();
				legacyMaterials[index]->shaderPath = paths[index];
				manager.InitializeMaterial(*legacyMaterials[index]);
			}
			material = legacyMaterials[index].get();
		}
		auto program = manager.FindShader(material->shaderPath);
		if (!program || !program->IsDrawable() || program->domain != "Widget")
		{
			const auto message = material->shaderPath + ": " + (program ? program->pipelineError : "Widget用マテリアルを利用できません");
			if (reportedShaderErrors.insert(message).second) Console::Log(message);
			continue;
		}
		SpriteVertex vertices[4];
		std::memcpy(vertices, call.vertices, sizeof(vertices));
		for (auto& vertex : vertices)
		{
			vertex.position.x = 2 * vertex.position.x / viewport.Width - 1;
			vertex.position.y = 1 - 2 * vertex.position.y / viewport.Height;
		}
		vertexBuffer->Update(context, vertices, static_cast<UINT>(sizeof(vertices)));

		auto overrides = WidgetDrawParameters(*material, call.params, call.srv.Get(), call.textureSize, call.color, call.decodeSrgb);
		try
		{
			program->Bind(context, material->parameters, overrides);
			vertexBuffer->Draw(context, 4);
		}
		catch (const std::exception& error)
		{
			const auto message = program->path + ": " + error.what();
			if (reportedShaderErrors.insert(message).second) Console::Log(message);
		}
		program->Unbind(context);
	}
	drawCalls.clear();
}
