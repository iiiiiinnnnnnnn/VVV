#pragma once

#include "SpriteWidget.h"

class ColorWidget : public SpriteWidget
{
public:
	ColorWidget(const std::string& name = "名前なし", WidgetShaderId shaderId = WidgetShaderId::Base,
		const Color& color = Color(1, 1, 1, 1));

	void OnAwake() override;
};
