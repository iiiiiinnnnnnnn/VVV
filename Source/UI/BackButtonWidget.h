#pragma once

#include "WidgetGroup.h"
#include "Application/Time/Clock.h"

class ButtonBarWidget;
class LabelButton;

class BackButtonWidget final : public WidgetGroup
{
public:
	BackButtonWidget(const std::string& name, std::function<void()> onBack,
		std::shared_ptr<ButtonBarWidget> buttonBar);

protected:
	void OnAwake() override;
	void OnStart() override;
	void OnUpdate() override;

private:
	void Back();

	std::function<void()> onBack;
	std::shared_ptr<ButtonBarWidget> buttonBar;
	std::shared_ptr<LabelButton> backButton;
	Countdown inputDelay{0.0f};
};
