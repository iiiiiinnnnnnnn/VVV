#pragma once

#include "WidgetGroup.h"
#include <functional>
#include "BackButtonWidget.h"

class ButtonBarWidget;

class ControlPage final : public WidgetGroup
{
public:
	ControlPage(const std::string& name, std::function<void()> onBack,
		std::shared_ptr<ButtonBarWidget> buttonBar);

protected:
	void OnAwake() override;
	void OnStart() override;
	void OnUpdate() override;

private:
	std::shared_ptr<WidgetGroup> controllers;

	std::function<void()> onBack;
	std::shared_ptr<ButtonBarWidget> buttonBar;
	std::shared_ptr<BackButtonWidget> backButton;
};
