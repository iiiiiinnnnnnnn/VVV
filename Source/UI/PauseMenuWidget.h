#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "WidgetGroup.h"
#include "SpriteWidget.h"

class LabelButton;
class ButtonBarWidget;
class ControlPage;

class PauseMenuWidget : public WidgetGroup
{
public:
	void OnAwake() override;
	using PauseChangedCallback = std::function<void(bool)>;
	using ReturnToTitleCallback = std::function<void()>;

	PauseMenuWidget(const std::string& name, PauseChangedCallback pauseChanged, ReturnToTitleCallback returnToTitle);

	void SetPaused(bool value);
	IS(paused)

protected:
	void OnUpdate() override;

private:
	void UpdateLayout();

	enum class Page
	{
		Main, Control
	};

	void SetPage(Page page);

	PauseChangedCallback pauseChanged;
	ReturnToTitleCallback returnToTitle;
	std::shared_ptr<SpriteWidget> dimmer;
	std::vector<std::shared_ptr<LabelButton>> mainButtons;
	std::shared_ptr<ButtonBarWidget> buttonBar;
	float transition = 0.0f;
	Countdown inputDelay{0.0f};
	bool paused = false;
	bool canPause = true;

	std::shared_ptr<WidgetGroup> mainPage;
	std::shared_ptr<ControlPage> controlPage;

	Page currentPage{Page::Main};

public:
	SETTER(canPause)
};
