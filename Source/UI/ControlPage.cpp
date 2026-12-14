#include "ControlPage.h"

#include <InputKit/InputKit.h>
#include <utility>
#include "Application/Time/GameTime.h"
#include "BuildingButtonBuilder.h"
#include "ButtonBarWidget.h"
#include "EventTrigger.h"
#include "LabelButton.h"
#include "MenuButtonWidget.h"
#include "SpriteWidget.h"
#include "XboxControllerWidget.h"
#include "WidgetShadow.h"

ControlPage::ControlPage(const std::string& name, std::function<void()> onBack,
	std::shared_ptr<ButtonBarWidget> buttonBar)
	: WidgetGroup(name), onBack(std::move(onBack)), buttonBar(std::move(buttonBar))
{
}

void ControlPage::OnAwake()
{
	auto controlLabel = std::make_shared<TextWidget>("Title", "Control", 40);
	controlLabel->SetAlignment(UITextAlignment::Center);
	controlLabel->rect.position = {0.0f, 100.0f};
	controlLabel->rect.size = {1920.0f, 50.0f};
	controlLabel->AddComponent<WidgetShadow>();
	AddChild(controlLabel);

	auto xboxControllerWidget = std::make_shared<XboxControllerWidget>(
		"XboxControllerWidget", std::weak_ptr<Object>{});
	xboxControllerWidget->rect.position = {960.0f, 600.0f};
	xboxControllerWidget->rect.size = {1920.0f, 1080.0f};
	xboxControllerWidget->rect.scale = {0.7f, 0.7f};
	xboxControllerWidget->rect.anchor = {0.5f, 0.5f};
	AddChild(xboxControllerWidget);
	
	const BuildingButtonBuilder buttons(this, {{"BACK", [this] { Back(); }}}, buttonBar);
	backButton = buttons.GetButtons().front();
	backButton->SetName("ControlBack");
	BuildingButtonBuilder::LayoutBackButton(*backButton, {220.0f, 972.0f});

	auto icon = AddChild(std::make_shared<SpriteWidget>("ButtonImage", "512w/Menu"));
	icon->rect.scale = {0.4f, 0.4f};
	icon->rect.position = {160.0f, 970.0f};
	icon->rect.anchor = {0.5f, 0.5f};
}

void ControlPage::SetOpen(bool open)
{
	SetActive(open);

	auto* trigger = backButton->GetComponent<EventTrigger>();
	trigger->SetInteractable(open);
	
	inputDelay.Reset(open ? 0.12f : 0.0f);
	if (!open) return;
	
	trigger->SetInputDelay(0.12f);
	trigger->Select();
	
	buttonBar->Follow(*backButton);
}

void ControlPage::OnUpdate()
{
	inputDelay.Update(Game::Time::unscaledDeltaTime);
	if (!inputDelay.IsRunning() && InputKit::InputSystem::Instance().IsDown("UIInput/Escape"))
	{
		Back();
		return;
	}
	WidgetGroup::OnUpdate();
}

void ControlPage::Back()
{
	if (onBack) onBack();
	MenuButtonWidget::PlayCancelSound();
}
