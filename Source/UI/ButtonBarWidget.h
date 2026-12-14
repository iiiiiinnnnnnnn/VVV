#pragma once

#include "SpriteWidget.h"

class ButtonBarWidget final : public SpriteWidget
{
public:
	ButtonBarWidget(const std::string& name);

	void Follow(const Widget& button);
	void Follow(const Vector2& targetPos)
	{
		this->targetPos = targetPos;
	}

protected:
	void OnUpdate() override;

private:
	Vector2 targetPos = Vector2::Zero;
};
