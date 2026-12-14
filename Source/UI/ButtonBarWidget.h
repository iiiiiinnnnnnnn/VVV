#pragma once

#include "SpriteWidget.h"

class ButtonBarWidget final : public SpriteWidget
{
public:
	ButtonBarWidget(const std::string& name);

	void Follow(const Vector2& position) { targetPosition = position; }

protected:
	void OnUpdate() override;

private:
	Vector2 targetPosition = Vector2::Zero;
};
