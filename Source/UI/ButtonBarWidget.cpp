#include "ButtonBarWidget.h"
#include "WidgetGroup.h"

#include "Application/Time/GameTime.h"
#include <algorithm>

ButtonBarWidget::ButtonBarWidget(const std::string& name)
	: SpriteWidget(name, "Resources/UI/btn_back.png")
{
	rect.size = {5760.0f /*1920.0f * 3.0f*/, 39.0f};
	rect.scale = {1.0f, 1.0f};
	rect.anchor = {0.5f, 0.5f};
}

void ButtonBarWidget::Follow(const Widget& button)
{
	Vector2 position = button.GetWorldCenter();
	if (GetParent() && !GetParent()->ScreenToLocal(position, position)) return;
	Follow(position);
}

void ButtonBarWidget::OnUpdate()
{
	const float blend = std::clamp(Game::Time::unscaledDeltaTime * 10.0f, 0.0f, 1.0f);
	rect.position = Vector2::Lerp(rect.position, targetPos, blend);
}
