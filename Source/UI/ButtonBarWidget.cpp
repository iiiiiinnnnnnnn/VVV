#include "ButtonBarWidget.h"

#include "Application/Time/GameTime.h"
#include <algorithm>

ButtonBarWidget::ButtonBarWidget(const std::string& name)
	: SpriteWidget(name, "Resources/UI/btn_back.png")
{
	rect.size = {1920.0f, 39.0f};
	rect.scale = Vector2::One;
	rect.anchor = {0.5f, 0.5f};
}

void ButtonBarWidget::OnUpdate()
{
	const float blend = std::clamp(Game::Time::unscaledDeltaTime * 10.0f, 0.0f, 1.0f);
	rect.position = Vector2::Lerp(rect.position, targetPosition, blend);
}
