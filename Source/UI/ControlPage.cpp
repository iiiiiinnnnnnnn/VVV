#include "ControlPage.h"
#include "BackButtonWidget.h"

#include <cmath>
#include <utility>
#include "Application/Time/GameTime.h"
#include "SpriteWidget.h"
#include "XboxControllerWidget.h"

ControlPage::ControlPage(const std::string& name, std::function<void()> onBack,
	std::shared_ptr<ButtonBarWidget> buttonBar)
	: WidgetGroup(name), onBack(std::move(onBack)), buttonBar(std::move(buttonBar))
{
}

void ControlPage::OnAwake()
{
	controllers = std::make_shared<WidgetGroup>("Controllers");
	AddChild(controllers);

	auto backPanel = std::make_shared<SpriteWidget>("BackPanel", "backpanel.png");
	backPanel->rect.position = {960.0f, 487.0f};
	backPanel->rect.anchor = {0.5f, 0.5f};
	backPanel->rect.size = {1600.0f, 796.0f};
	backPanel->rect.scale = {0.9f, 0.9f};
	controllers->AddChild(backPanel);

	auto xboxControllerWidget = std::make_shared<XboxControllerWidget>(
		"XboxControllerWidget", std::weak_ptr<Object>{});
	xboxControllerWidget->rect.position = {960.0f, 531.0f};
	xboxControllerWidget->rect.size = {1920.0f, 1080.0f};
	xboxControllerWidget->rect.scale = {0.7f, 0.7f};
	xboxControllerWidget->rect.anchor = {0.5f, 0.5f};
	controllers->AddChild(xboxControllerWidget);

	backButton = AddChild(std::make_shared<BackButtonWidget>("ControlBack", onBack, buttonBar));
}

void ControlPage::OnStart()
{
	controllers->rect.position.y = -400.0f;
}

void ControlPage::OnUpdate()
{
	controllers->rect.position.y = std::lerp(
		controllers->rect.position.y, 0.0f, 5.0f * Game::Time::unscaledDeltaTime);

	WidgetGroup::OnUpdate();
}
