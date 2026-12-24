#pragma once

#include "Core/Foundation/Property.h"

#include "UIFont.h"
#include "Widget.h"

// インスペクタの選択肢
template<>
struct ImBynder::Draw::EnumItems<UITextAlignment>
{
	inline static constexpr std::array<std::pair<UITextAlignment, const char*>, 3> values{{
		{UITextAlignment::Left, "左"},
		{UITextAlignment::Center, "中"},
		{UITextAlignment::Right, "右"},
	}};
};

class TextWidget : public Widget
{
public:
	void OnAwake() override;

	TextWidget(const std::string& name, const std::string& text, float fontSize = 36.0f,
		const std::string& fontPath = "");

	bool SetFont(const std::string& path);
	GETTER(fontPath)

	GETTER(text)
	GETTER(textAngle)
	GETTER(shaderId)

	GETTER_MUTABLE(renderParams)
	void DrawShadow(const RenderContext& rc, const Vector2& offset,
		const Color& color) override;

protected:
	void OnRender(const RenderContext& rc) override;

	void DrawFont(const Vector2& topLeft, const Color& drawColor);

	std::string text;
	Vector2 textOffset = Vector2::Zero;
	std::shared_ptr<UIFont> font;
	std::string fontPath;
	float fontSize = 36.0f;
	float textAngle = 0.0f;
	Color color = Color(1, 1, 1, 1);
	UITextAlignment alignment = UITextAlignment::Left;

private:
	WidgetShaderId shaderId = WidgetShaderId::Base;
	WidgetRenderParams renderParams;

public:
	SETTER(color)
	SETTER(text)
	SETTER(textOffset)
	SETTER(textAngle)
	SETTER(fontSize)
	SETTER(alignment)
	SETTER(shaderId)

private:
	// インスペクタ
	void DrawTextSettings();
	ImGui::bynder_custom textSettings{this, "テキストとフォント", [this] { DrawTextSettings(); }};
	ImGui::bynder_view<float> fontSizeView{this, "フォントサイズ", fontSize, true, ImGui::FlagType::standard, {.speed = 1.0f, .min = 1.0f, .max = FLT_MAX}};
	ImGui::bynder_view<float> textAngleView{this, "文字角度", textAngle, true, ImGui::FlagType::degrees, {.speed = 0.1f}};
	ImGui::bynder_view<Color> colorView{this, "色", color, true, ImGui::FlagType::standard};
	ImGui::bynder_view<UITextAlignment> alignmentView{this, "アライン", alignment, true, ImGui::FlagType::standard};
};
