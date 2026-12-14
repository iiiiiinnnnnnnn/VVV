#pragma once

#include <Dx11Kit/Dx11Kit.h>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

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

	std::vector<std::shared_ptr<LabelButton>>& GetButtons()
	{
		return buttons;
	}
	const std::vector<std::shared_ptr<LabelButton>>& GetButtons() const
	{
		return buttons;
	}

private:
	std::vector<std::shared_ptr<LabelButton>> buttons;
};
