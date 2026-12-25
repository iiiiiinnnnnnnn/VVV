#pragma once

#include "Core/Foundation/Property.h"

#include "Rendering/Shader/Shader.h"
#include "Rendering/Core/Material.h"
#include "Rendering/Core/RenderContext.h"
#include "Rendering/Core/WidgetRenderParams.h"
#include "Resource/Texture.h"

class SpriteRenderer
{
public:
	SpriteRenderer(ID3D11Device* device);
	~SpriteRenderer() {}

	void Draw(WidgetShaderId shaderId, std::shared_ptr<Texture> texture, Vector3 dxyz, Vector2 dwh, Vector2 sxy, Vector2 swh, float angle,
	          const Color& color = Color(1, 1, 1, 1), const WidgetRenderParams* params = nullptr);

	void Draw(std::shared_ptr<const Material> material, std::shared_ptr<Texture> texture, Vector3 position, Vector2 size,
	          Vector2 sourcePosition, Vector2 sourceSize, float angle, const Color& color = Color(1, 1, 1, 1),
	          const WidgetRenderParams* params = nullptr);

	void Render(const RenderContext& rc);

	GETTER(alpha)
	GETTER(transform)

private:
	Matrix transform = Matrix::Identity;
	float alpha = 1.0f;
	struct SpriteVertex
	{
		Vector3 position;
		Vector2 texcoord;
		float alpha = 1.0f;
	};

	struct DrawInfo
	{
		std::shared_ptr<const Material> material;
		WidgetShaderId shaderId;
		SpriteVertex vertices[4];
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
		Vector2 textureSize;
		Color color;
		bool decodeSrgb = false;
		const WidgetRenderParams* params;
	};
	DrawInfo BuildDrawInfo(WidgetShaderId shaderId, std::shared_ptr<Texture> texture, Vector3 dxyz, Vector2 dwh, Vector2 sxy, Vector2 swh,
	                       float angle, const Color& color, const WidgetRenderParams* params);
	DrawInfo BuildDrawInfo(WidgetShaderId shaderId, ID3D11ShaderResourceView* srv, Vector2 textureSize, Vector3 dxyz, Vector2 dwh,
	                       Vector2 sxy, Vector2 swh, float angle, const Color& color, const WidgetRenderParams* params);

	std::array<std::shared_ptr<Material>, static_cast<size_t>(WidgetShaderId::EnumCount)> legacyMaterials;
	std::unordered_set<std::string> reportedShaderErrors;
	std::vector<DrawInfo> drawCalls;
	std::unique_ptr<Gpu::VertexBuffer> vertexBuffer;

public:
	SETTER(transform)
	SETTER_VALUE(alpha, std::clamp(value, 0.0f, 1.0f))
};
