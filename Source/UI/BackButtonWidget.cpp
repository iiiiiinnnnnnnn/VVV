#include "BackButtonWidget.h"

#include "Audio/SoundSystem.h"

#include <InputKit/InputKit.h>

#include "Application/Time/GameTime.h"
#include "BuildingButtonBuilder.h"
#include "ButtonBarWidget.h"
#include "EventTrigger.h"
#include "LabelButton.h"
#include "SpriteWidget.h"

BackButtonWidget::BackButtonWidget(const std::string& name, std::function<void()> onBack,
	std::shared_ptr<ButtonBarWidget> buttonBar)
	: WidgetGroup(name), onBack(std::move(onBack)), buttonBar(std::move(buttonBar))
{
}

void BackButtonWidget::OnAwake()
{
	const BuildingButtonBuilder buttons(this, {{"BACK", [this] { Back(); }}}, buttonBar);
	backButton = buttons.Get_buttons().front();
	BuildingButtonBuilder::LayoutBackButton(*backButton, {220.0f, 972.0f});

	auto icon = AddChild(std::make_shared<SpriteWidget>("ButtonImage", "512w/Menu"));
	icon->rect.scale = {0.4f, 0.4f};
	icon->rect.position = {160.0f, 970.0f};
	icon->rect.anchor = {0.5f, 0.5f};
}

void BackButtonWidget::OnStart()
{
	auto* trigger = backButton->GetComponent<EventTrigger>();
	trigger->Set_interactable(true);
	inputDelay.Reset(0.12f);
	trigger->SetInputDelay(0.12f);
	trigger->Select();
	if (buttonBar) buttonBar->Follow(*backButton);
}

void BackButtonWidget::OnUpdate()
{
	inputDelay.Update(Game::Time::unscaledDeltaTime);
	if (!inputDelay.Is_running() && InputKit::InputSystem::Instance().IsDown("UIInput/Escape"))
	{
		Back();

		return;
	}
	WidgetGroup::OnUpdate();
}

void BackButtonWidget::Back()
{
	if (onBack) onBack();
	SoundSystem::Instance().Play("SE/UI/ButtonCancel");
}
