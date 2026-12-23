#pragma once

#include "Core/Foundation/Property.h"

#include "UIFont.h"
#include "Widget.h"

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
	void OnDrawGUI() override;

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
};
