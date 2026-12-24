#pragma once

#include "Core/Foundation/Property.h"

#include "Widget.h"
#include "Rendering/Renderer/SpriteRenderer.h"

// インスペクタの選択肢
template<>
struct ImBynder::Draw::EnumItems<WidgetShaderId>
{
	inline static constexpr std::array<std::pair<WidgetShaderId, const char*>, 5> values{{
		{WidgetShaderId::Base, "標準"},
		{WidgetShaderId::GaussianFilter, "ガウスぼかし"},
		{WidgetShaderId::Vignette, "ビネット"},
		{WidgetShaderId::Dissolve, "ディゾルブ"},
		{WidgetShaderId::Wave, "波"},
	}};
};

class SpriteWidget : public Widget
{
public:
	SpriteWidget(const std::string& name, std::filesystem::path spritePath,
		WidgetShaderId shaderId = WidgetShaderId::Base,
		const Color& color = Color(1, 1, 1, 1),
		WidgetRenderParams renderParams = {});
	SpriteWidget(const std::string& name, std::shared_ptr<Texture> texture,
		WidgetShaderId shaderId = WidgetShaderId::Base,
		const Color& color = Color(1, 1, 1, 1),
		WidgetRenderParams renderParams = {});
	void OnAwake() override;
	void DrawShadow(const RenderContext& rc, const Vector2& offset, const Color& color) override;

	Texture* GetTexture() const { return texture.get(); }

	GETTER(shaderId)
	GETTER(color)
	GETTER(horizontalFill)
	void SetSourceRect(const Vector2& position, const Vector2& size)
	{
		sourcePosition = position;
		sourceSize = size;
		useSourceRect = true;
	}
	void ClearSourceRect() { useSourceRect = false; }

	GETTER_MUTABLE(renderParams)

protected:
	void OnRender(const RenderContext& rc) override;

private:
	void DrawSprite(const Vector2& offset, const Color& drawColor,
		WidgetShaderId drawShader, const WidgetRenderParams* params);

	std::filesystem::path spritePath;
	std::shared_ptr<Texture> texture;
	WidgetShaderId shaderId;
	Color color;
	float horizontalFill = 1.0f;
	Vector2 sourcePosition = Vector2::Zero;
	Vector2 sourceSize = Vector2::Zero;
	bool useSourceRect = false;
	WidgetRenderParams renderParams;

public:
	SETTER(color)
	SETTER(shaderId)
	SETTER_VALUE(texture, std::move(value))
	SETTER_VALUE(horizontalFill, std::clamp(value, 0.0f, 1.0f))

private:
	// インスペクタ
	ImGui::bynder_text textureText{this, "テクスチャ", [this] {
		if (!texture) return "なし";
		return texture->Get_shaderResourceView() ? "読み込み済み" : "未読み込み";
	}};
	ImGui::bynder_view<Color> colorView{this, "色", color, true, ImGui::FlagType::standard};
	ImGui::bynder_view<WidgetShaderId> shaderView{this, "シェーダー", shaderId, true, ImGui::FlagType::standard};
	void DrawShaderParams();
	ImGui::bynder_custom shaderParams{this, "シェーダー設定", [this] { DrawShaderParams(); }};
	ImGui::bynder_view<float> fillView{this, "横方向の表示割合", horizontalFill, true, ImGui::FlagType::_1_percent, {.speed = 0.01f, .min = 0.0f, .max = 1.0f}};
};
