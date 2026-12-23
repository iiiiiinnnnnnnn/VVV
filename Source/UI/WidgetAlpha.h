#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class WidgetAlpha : public Component
{
public:
	WidgetAlpha(Object* owner, float alpha = 1.0f);
	const char* GetDebugName() const override { return "ウィジェット透明度"; }

	GETTER(alpha)

protected:
	void OnDrawGUI() override;

private:
	float alpha = 1.0f;

public:
	SETTER_VALUE(alpha, std::clamp(value, 0.0f, 1.0f))
};
