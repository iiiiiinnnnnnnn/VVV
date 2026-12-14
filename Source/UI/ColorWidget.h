#pragma once

#include "SpriteWidget.h"

class ColorWidget : public SpriteWidget
{
public:
	ColorWidget(const std::string& name = "noname", SpriteShaderId shaderId = SpriteShaderId::Base,
		const Color& color = Color(1, 1, 1, 1));
	void OnAwake() override;
};
