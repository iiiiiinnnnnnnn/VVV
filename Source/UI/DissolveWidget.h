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

private:
	// インスペクタ
	ImGui::bynder_view<float> amountView{this, "ディソルブ影響度", renderParams.dissolve.amount, true, ImGui::FlagType::_1_percent, {.speed = 0.01f, .min = 0.0f, .max = 1.0f}};
	ImGui::bynder_view<float> maskScaleView{this, "ノイズの表示範囲", renderParams.dissolve.maskScale, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 10.0f}};
	ImGui::bynder_view<float> softnessView{this, "境界の柔らかさ", renderParams.dissolve.softness, true, ImGui::FlagType::standard, {.speed = 0.005f, .min = 0.0f, .max = 0.5f}};
	ImGui::bynder_text maskText{this, "マスク", [this] { return renderParams.dissolve.mask ? "設定済み" : "未設定"; }};
};
