#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class WidgetAlpha : public Component
{
public:
	WidgetAlpha(Object* owner, float alpha = 1.0f);
	const char* GetDebugName() const override { return "ウィジェット透明度"; }

	GETTER(alpha)

private:
	float alpha = 1.0f;

public:
	SETTER_VALUE(alpha, std::clamp(value, 0.0f, 1.0f))

private:
	// インスペクタ
	ImGui::bynder_view<float> alphaView{this, "透明度", [this] { return alpha; },
		[this](float value) { Set_alpha(value); }, true, ImGui::FlagType::_1_percent, {.speed = 0.01f, .min = 0.0f, .max = 1.0f}};
};
