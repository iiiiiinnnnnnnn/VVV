#pragma once

#include "Scene.h"
#include <vector>

class Actor;
class WidgetGroup;
class TitleLogoWidget;
class ButtonBarWidget;
class XboxControllerWidget;
class LabelButton;
class DummyPlayer;
class DummyAracore;

class TitleScene : public Scene
{
public:
	TitleScene();
	~TitleScene() override;

protected:
	void OnInit() override;
	void OnUpdate() override;
	void OnDrawGUI() override;
	bool UsesGameDebugGUI() const override;
	MouseCursorMode GetMouseCursorMode() const override { return MouseCursorMode::VisibleFree; }

private:
	enum class MenuAction
	{
		Play,
		Control,
		Exit,
		VmdlEditor,
		VstgEditor,
		Resources
	};
	enum class MenuPage
	{
		Main,
		Control,
		Resources
	};

	void OnMenuSelected(MenuAction action);
	void CreateTitleUI();
	void SetMenuPage(MenuPage page);
	void SetButtonsInteractable(bool interactable);
	void DrawResources();
	void CreateTitleWorld();
	void RequestExit();
	std::shared_ptr<WidgetGroup> titleHud;
	std::shared_ptr<WidgetGroup> mainHud;
	std::shared_ptr<WidgetGroup> buttonsHud;
	std::shared_ptr<WidgetGroup> debugsHud;
	std::shared_ptr<TitleLogoWidget> titleLogo;
	std::shared_ptr<ButtonBarWidget> buttonBarWidget;
	std::shared_ptr<XboxControllerWidget> xboxControllerWidget;
	std::shared_ptr<WidgetGroup> controlHud;
	std::shared_ptr<LabelButton> controlBackButton;
	std::vector<std::shared_ptr<LabelButton>> menuButtons;
	MenuPage menuPage = MenuPage::Main;
	bool loadRequested = false;
	bool exitRequested = false;

	std::shared_ptr<DummyPlayer> player;
	std::shared_ptr<DummyAracore> aracore;

	float waitTimer = 0.0f;
};