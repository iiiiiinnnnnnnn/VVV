#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

// Widgetへ影描画を追加する(影対応してるやつのみ)
class WidgetShadow : public Component
{
public:
	WidgetShadow(Object* owner, const Vector2& offset = Vector2(3.0f, 3.0f),
		const Color& color = Color(0.0f, 0.0f, 0.0f, 0.7f));

	const char* GetDebugName() const override { return "ウィジェットシャドウ"; }

	GETTER(offset)
	GETTER(color)

protected:
	void OnRender(const RenderContext& rc) override;
	void OnDrawGUI() override;

private:
	Vector2 offset;
	Color color;

public:
	SETTER(offset)
	SETTER(color)
};
