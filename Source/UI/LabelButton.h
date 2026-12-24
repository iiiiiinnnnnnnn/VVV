#pragma once

#include "Core/Foundation/Property.h"

#include "TextWidget.h"

class LabelButton : public TextWidget
{
public:
	LabelButton(const std::string& name, const std::string& label, float fontSize = 42.0f,
		const std::string& fontPath = "");

	void Set_offset(const Vector2& value) { Set_textOffset(value); }

protected:
	void OnRender(const RenderContext& rc) override;

private:
	Color normalColor = Color(0.86f, 0.91f, 0.95f, 1.0f);
	Color highlightColor = Color(0.82f, 0.97f, 1.0f, 1.0f);

public:
	SETTER(normalColor)
	SETTER(highlightColor)

private:
	// インスペクタ
	ImGui::bynder_view<Color> normalColorView{this, "通常色", normalColor, true, ImGui::FlagType::standard};
	ImGui::bynder_view<Color> highlightColorView{this, "選択色", highlightColor, true, ImGui::FlagType::standard};
	ImGui::bynder_view<Vector2> offsetView{this, "オフセット", textOffset, true, ImGui::FlagType::standard, {.speed = 1.0f}};
};
