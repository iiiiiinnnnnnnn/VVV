#pragma once

#include "Core/Foundation/Property.h"


class WidgetGroup;
class LabelButton;
class ButtonBarWidget;

class BuildingButtonBuilder
{
public:
	BuildingButtonBuilder(WidgetGroup* parent,
		const std::vector<std::pair<std::string, std::function<void()>>>& buttonInfos,
		std::shared_ptr<ButtonBarWidget> buttonBar = {});

	static void LayoutMainButton(LabelButton& button, const Vector2& position);
	static void LayoutBackButton(LabelButton& button, const Vector2& position);


	GETTER_MUTABLE(buttons)

private:
	std::vector<std::shared_ptr<LabelButton>> buttons;
};
