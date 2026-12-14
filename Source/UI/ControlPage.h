#pragma once

#include "WidgetGroup.h"
#include "Application/Time/Timer.h"
#include <functional>

class ButtonBarWidget;
class LabelButton;

class ControlPage final : public WidgetGroup
{
public:
	ControlPage(const std::string& name, std::function<void()> onBack,
		std::shared_ptr<ButtonBarWidget> buttonBar);

	void SetOpen(bool open);

protected:
	void OnAwake() override;
	void OnUpdate() override;

private:
	void Back();

	std::function<void()> onBack;
	std::shared_ptr<ButtonBarWidget> buttonBar;
	std::shared_ptr<LabelButton> backButton;
	Game::Timer inputDelay{0.0f};
};
