#pragma once

#include "WidgetGroup.h"

class ButtonBarWidget;

class ResourcePage final : public WidgetGroup
{
public:
	ResourcePage(const std::string& name, std::function<void()> onBack,
		std::shared_ptr<ButtonBarWidget> buttonBar);
	void DrawWindow();

protected:
	void OnAwake() override;

private:
	std::function<void()> onBack;
	std::shared_ptr<ButtonBarWidget> buttonBar;
};
