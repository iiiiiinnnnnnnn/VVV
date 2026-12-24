#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class Texture;

// 水面専用の描画コンポーネント
class WaterRenderer : public Component
{
public:
	WaterRenderer(Object* owner);
	void OnAwake() override;
	void OnRender(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_WATER " 水面描画"; }

	struct Settings
	{
		Color shallowColor = {0.08f, 0.42f, 0.58f, 0.62f};
		Color deepColor = {0.015f, 0.08f, 0.18f, 0.82f};
		float waveScale = 0.7f;
		float waveSpeed = 0.25f;
		float waveStrength = 0.12f;
		float fresnelPower = 4.0f;
		float fresnelStrength = 0.5f;
		float opacity = 0.68f;
		float shoreFadeDistance = 0.6f;
	};
	GETTER(settings)

	void ApplyUnderwaterContext(RenderContext& rc) const;

private:
	struct Vertex
	{
		Vector3 position;
		Vector2 uv;
	};

	struct ConstantBuffer
	{
		Matrix viewProjection;
		Matrix world;
		Matrix inverseViewProjection;
		Vector3 cameraPosition;
		float cameraPadding;
		Color shallowColor;
		Color deepColor;
		float waveScale;
		float waveSpeed;
		float waveStrength;
		float fresnelPower;
		float fresnelStrength;
		float opacity;
		Vector2 screenSize;
		Vector2 windDirection;
		float textureTiling;
		float normalIntensity;
		Vector3 lightPadding;
		float shininess;
		float shoreFadeDistance;
		float shorePadding[3];
	};

	Settings settings;
	std::unique_ptr<Gpu::VertexBuffer> vertexBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> constantBuffer;
	std::unique_ptr<Gpu::VertexShader> vertexShader;
	std::unique_ptr<Gpu::PixelShader> pixelShader;
	std::shared_ptr<Texture> normalTexture;
	std::shared_ptr<Texture> heightTexture;
	std::shared_ptr<Texture> foamTexture;
	UINT vertexCount = 0;

public:
	SETTER(settings)
};
