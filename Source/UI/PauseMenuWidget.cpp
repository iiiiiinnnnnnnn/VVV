#include "PauseMenuWidget.h"

#include "Audio/SoundSystem.h"
#include <InputKit/InputKit.h>

#include "Application/Time/GameTime.h"
#include "ColorWidget.h"
#include "Rendering/Core/Graphics.h"
#include "EventTrigger.h"
#include "LabelButton.h"
#include "ControlPage.h"
#include "BuildingButtonBuilder.h"
#include "ButtonBarWidget.h"

PauseMenuWidget::PauseMenuWidget(const std::string& name, PauseChangedCallback pauseChanged, ReturnToTitleCallback returnToTitle)
	: WidgetGroup(name), pauseChanged(std::move(pauseChanged)),
	  returnToTitle(std::move(returnToTitle))
{
}

void PauseMenuWidget::OnAwake()
{
	WidgetGroup::OnAwake();

	dimmer = AddChild(std::make_shared<ColorWidget>(
		"Background Dimmer", WidgetShaderId::Base, Color(0.01f, 0.02f, 0.04f, 0.74f)));
	buttonBar = AddChild(std::make_shared<ButtonBarWidget>("ButtonBarWidget"));
	mainPage = AddChild(std::make_shared<WidgetGroup>("MainPage"));

	const BuildingButtonBuilder buttons(mainPage.get(), {
		{"RESUME", [this] {
			SetPaused(false);
			SoundSystem::Instance().Play("SE/UI/ButtonClick");
		}},
		{"CONTROL", [this] {
			SetPage(Page::Control);
			SoundSystem::Instance().Play("SE/UI/ButtonClick");
		}},
		{"RETURN TO TITLE", [this] {
			if (returnToTitle) returnToTitle();
			SoundSystem::Instance().Play("SE/UI/ButtonClick");
		}}
	}, buttonBar);
	mainButtons = buttons.Get_buttons();

	UpdateLayout();
	SetChildrenActive(false);
}

void PauseMenuWidget::SetPaused(bool value)
{
	if (paused == value || (value && !canPause)) return;

	paused = value;
	transition = 0.0f;
	dimmer->Set_active(paused);
	SetPage(Page::Main);

	if (paused)
	{
		UpdateLayout();
		buttonBar->SetScreenPosition(mainButtons.front()->GetWorldCenter());
		buttonBar->Follow(*mainButtons.front());
	}

	if (pauseChanged) pauseChanged(paused);
}

void PauseMenuWidget::SetPage(Page page)
{
	currentPage = page;

	const bool mainActive = paused && page == Page::Main;
	const bool controlActive = paused && page == Page::Control;

	mainPage->Set_active(mainActive);

	if (controlPage)
	{
		controlPage->Destroy();
		controlPage.reset();
	}

	if (controlActive)
	{
		controlPage = AddChild(std::make_shared<ControlPage>(
			"ControlPage", [this] { SetPage(Page::Main); }, buttonBar));
	}

	buttonBar->Set_active(paused);
	inputDelay.Reset(paused ? 0.12f : 0.0f);

	for (const auto& button : mainButtons)
	{
		auto* trigger = button->GetComponent<EventTrigger>();
		trigger->Set_interactable(mainActive);
		if (mainActive) trigger->SetInputDelay(0.12f);
	}
	if (mainActive)
	{
		mainButtons.front()->GetComponent<EventTrigger>()->Select();
		buttonBar->Follow(*mainButtons.front());
	}
}

void PauseMenuWidget::OnUpdate()
{
	if (!canPause && paused) SetPaused(false);

	const auto& input = InputKit::InputSystem::Instance();
	if (input.IsDown("PlayerInput/Pause"))
	{
		if (!paused) SetPaused(true);
		else if (currentPage == Page::Main && !inputDelay.Is_running()) SetPaused(false);
	}
	if (paused)
	{
		inputDelay.Update(Game::Time::unscaledDeltaTime);
		if (currentPage == Page::Main && !inputDelay.Is_running() && input.IsDown("UIInput/Cancel"))
		{
			SetPaused(false);
			SoundSystem::Instance().Play("SE/UI/ButtonCancel");
		}
	}
	if (paused)
	{
		transition = std::min(transition + Game::Time::unscaledDeltaTime * 6.5f, 1.0f);
		UpdateLayout();
	}
	WidgetGroup::OnUpdate();
}

void PauseMenuWidget::UpdateLayout()
{
	const float width = Game::Graphics::ScreenWidth;
	if (width <= 0.0f || Game::Graphics::ScreenHeight <= 0.0f) return;

	const Vector2 offset(std::pow(1.0f - transition, 3.0f) * width * 0.05f, 0);

	dimmer->rect.position = Vector2::Zero;
	dimmer->rect.size = {width, Game::Graphics::ScreenHeight};
	dimmer->rect.anchor = Vector2::Zero;
	dimmer->rect.angle = 0.0f;
	dimmer->Set_color(Color(0.01f, 0.02f, 0.04f, 0.74f * transition));

	const float centerY = Game::Graphics::ScreenHeight * 0.5f;
	const float halfRows = static_cast<float>(mainButtons.size() - 1) * 0.5f;
	for (size_t i = 0; i < mainButtons.size(); ++i)
	{
		BuildingButtonBuilder::LayoutMainButton(*mainButtons[i],
			Vector2(width * 0.5f, centerY + (static_cast<float>(i) - halfRows) * 39.0f) + offset);
	}
}
