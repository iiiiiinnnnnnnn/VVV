#pragma once

#include "Application/Time/Timer.h"

#include <memory>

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

  private:
	std::shared_ptr<TextWidget> resourceFileIsLoading = nullptr;
};
