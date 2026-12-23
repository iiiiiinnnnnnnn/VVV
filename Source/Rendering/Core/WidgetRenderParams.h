#pragma once

enum class WidgetShaderId
{
	Base,
	GaussianFilter,
	Vignette,
	Dissolve,
	Wave,

	EnumCount
};

class Texture;

struct WidgetDissolveParams
{
	std::shared_ptr<Texture> mask;
	float amount = 0.0f;
	float maskScale = 1.0f;
	float softness = 0.0f;
	bool useTextureAlpha = true;
};

struct WidgetVignetteParams
{
	Vector2 center = {0.5f, 0.5f};
	float intensity = 1.29f;
	float smoothness = 0.7f;
	bool rounded = false;
	float roundness = 1.0f;
};

struct WidgetWaveParams
{
	float speed = 3.0f;
	float frequency = 0.03f;
	float minAlpha = 0.2f;
};

struct WidgetRenderParams
{
	WidgetVignetteParams vignette;
	WidgetDissolveParams dissolve;
	WidgetWaveParams wave;
};
