#pragma once

#include "Application/Time/Timer.h"
#include "WidgetGroup.h"
#include "SpriteWidget.h"

#include <functional>
#include <memory>
#include <vector>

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
	bool IsPaused() const { return paused; }
	void SetCanPause(bool value) { canPause = value; }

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
	Game::Timer inputDelay{0.0f};
	bool paused = false;
	bool canPause = true;

	std::shared_ptr<WidgetGroup> mainPage;
	std::shared_ptr<ControlPage> controlPage;

	Page currentPage{Page::Main};
};
