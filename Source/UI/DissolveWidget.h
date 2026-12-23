#pragma once

#include "Core/Foundation/Property.h"

#include "Widget.h"
#include "Rendering/Core/WidgetRenderParams.h"

class DissolveWidget : public Widget
{
public:
	void OnAwake() override;

	DissolveWidget(const std::string& name = "ディソルブ",
		const std::string& maskPath = "Resources/UI/dissolve_animation.png");

	void Set_texture(const std::string& path);
	void Set_texture(const std::shared_ptr<Texture>& value);
	void SetDissolveMask(const std::string& path);

	GETTER_NAMED(renderParams.dissolve.amount, dissolveAmount)

protected:
	GETTER(renderParams)

	void OnRender(const RenderContext& rc) override;
	void OnDrawGUI() override;
	void DrawSprite(const std::shared_ptr<Texture>& texture, const Vector2& position,
		const Vector2& size, const Vector2& sourceSize, float angle, const Color& color);

private:
	Color color = Color(1, 1, 1, 1);
	std::shared_ptr<Texture> texture;
	WidgetRenderParams renderParams;

private:
	std::string maskPath;
	std::string texturePath;

public:
	SETTER(color)
	SETTER_NAMED(renderParams.dissolve.amount, dissolveAmount, std::clamp(value, 0.0f, 1.0f))
	SETTER_NAMED(renderParams.dissolve.useTextureAlpha, useTextureAlpha, value)
	SETTER_NAMED(renderParams.dissolve.maskScale, dissolveMaskScale, std::clamp(value, 0.01f, 10.0f))
	SETTER_NAMED(renderParams.dissolve.softness, dissolveSoftness, std::clamp(value, 0.0f, 0.5f))
};
