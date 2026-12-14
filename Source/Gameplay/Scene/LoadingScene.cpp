#include "LoadingScene.h"
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>

#include <InputKit/InputKit.h>
#include "Application/Time/GameTime.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "UI/ColorWidget.h"
#include "Rendering/Core/Graphics.h"
#include "UI/SpriteWidget.h"
#include "UI/Widget.h"
#include "UI/TextWidget.h"
#include "UI/UIFont.h"
#include "UI/UILayout.h"

LoadingScene::LoadingScene() = default;

LoadingScene::~LoadingScene()
{
	Uninit();
}

void LoadingScene::OnInit()
{
	resourceFileIsLoading =
		std::make_shared<TextWidget>("ldt", "LOADING...", 28, "Cinzel");
	resourceFileIsLoading->SetColor({1, 1, 1, 1});
	resourceFileIsLoading->SetShaderId(SpriteShaderId::Wave);
	resourceFileIsLoading->SetAlignment(UITextAlignment::Center);
	resourceFileIsLoading->SetAffectedByPostProcess(false);

	UILayout::Apply(resourceFileIsLoading, {0.5f, 0.95f}, {0.8f, 0.05f},
		25, Vector2::Zero, {0.5f, 0.5f});

	widgetManager.Register(resourceFileIsLoading);

	auto font = UIFont::Load(resourceFileIsLoading->GetFontPath());
	if (font) font->MeasureWidth(resourceFileIsLoading->GetText(), 25.0f);
}

Scene::MouseCursorMode LoadingScene::GetMouseCursorMode() const
{
	return SceneManager::Instance().IsLoading()
		? MouseCursorMode::HiddenFree : MouseCursorMode::VisibleFree;
}
