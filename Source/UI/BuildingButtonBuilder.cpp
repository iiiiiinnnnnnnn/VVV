#include "BuildingButtonBuilder.h"
#include "LabelButton.h"
#include "EventTrigger.h"
#include "WidgetShadow.h"
#include "WidgetGroup.h"
#include "ButtonBarWidget.h"

BuildingButtonBuilder::BuildingButtonBuilder(
	WidgetGroup* parent, const std::vector<std::pair<std::string, std::function<void()>>>& buttonInfos,
	std::shared_ptr<ButtonBarWidget> buttonBar)
{
	for (const auto& [label, callback] : buttonInfos)
	{
		auto button = std::make_shared<LabelButton>(label, label, 161.0f);
		auto* trigger = button->AddComponent<EventTrigger>();

		trigger->SetNavigation(UINavigation::Vertical);
		trigger->SetWrapNavigation(true);
		trigger->SetInteractable(false);
		trigger->AddActivationListener(callback);

		if (buttonBar)
		{
			const auto follow = [bar = buttonBar, target = button.get()](UIEventData&) {
				bar->Follow(*target);
			};
			trigger->AddListener(EventTriggerType::Select, follow);
			trigger->AddListener(EventTriggerType::PointerEnter, follow);
		}

		button->SetFont("Cinzel");
		button->AddComponent<WidgetShadow>();

		buttons.push_back(parent->AddChild(button));
	}
}

void BuildingButtonBuilder::LayoutMainButton(LabelButton& button, const Vector2& position)
{
	if (!button.GetAutoLayout()) return;
	button.rect.position = position;
	button.rect.angle = 0.0f;
	button.rect.size = {1920.0f, 195.0f};
	button.rect.scale = {0.2f, 0.2f};
	button.rect.anchor = {0.5f, 0.5f};
	button.SetFontSize(161.0f);
	button.SetTextAngle(0.0f);
	button.SetOffset(Vector2::Zero);
	button.SetAlignment(UITextAlignment::Center);
}

void BuildingButtonBuilder::LayoutBackButton(LabelButton& button, const Vector2& position)
{
	LayoutMainButton(button, position);
	if (button.GetAutoLayout()) button.rect.size = {2000.0f, 350.0f};
}
