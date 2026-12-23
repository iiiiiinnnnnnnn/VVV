#pragma once

#include "Application/Time/Clock.h"
#include "Scene.h"

class SpriteWidget;
class Widget;
class TextWidget;

class LoadingScene : public Scene
{
  public:
	LoadingScene();
	~LoadingScene() override;

	MouseCursorMode GetMouseCursorMode() const override;

  protected:
	void OnInit() override;
	void OnUpdate() override;
	void OnDrawOverlayGUI() override;

  private:
	std::shared_ptr<TextWidget> resourceFileIsLoading = nullptr;
};
