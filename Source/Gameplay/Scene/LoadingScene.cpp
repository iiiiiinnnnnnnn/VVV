#include "LoadingScene.h"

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

LoadingScene::LoadingScene() = default;

LoadingScene::~LoadingScene()
{
	Uninit();
}

void LoadingScene::OnInit()
{
	resourceFileIsLoading = std::make_shared<TextWidget>("ldt", "LOADING...", 28, "Cinzel");
	resourceFileIsLoading->Set_color({1, 1, 1, 1});
	resourceFileIsLoading->Set_shaderId(WidgetShaderId::Wave);
	resourceFileIsLoading->Set_alignment(UITextAlignment::Center);

	const Vector2 screenSize(Game::Graphics::ScreenWidth, Game::Graphics::ScreenHeight);
	resourceFileIsLoading->rect.position = screenSize * Vector2(0.5f, 0.95f);
	resourceFileIsLoading->rect.size = screenSize * Vector2(0.8f, 0.05f);
	resourceFileIsLoading->rect.anchor = {0.5f, 0.5f};
	resourceFileIsLoading->Set_fontSize(25.0f * std::clamp(screenSize.y / 1080.0f, 0.65f, 1.5f));

	Widget::Register(resourceFileIsLoading);

	auto font = UIFont::Load(resourceFileIsLoading->Get_fontPath());
	if (font) font->MeasureWidth(resourceFileIsLoading->Get_text(), 25.0f);
}

void LoadingScene::OnUpdate()
{
	if (!SceneManager::Instance().GetLastLoadError().empty()) resourceFileIsLoading->Set_text("LOAD FAILED");
}

void LoadingScene::OnDrawOverlayGUI()
{
	const std::string error = SceneManager::Instance().GetLastLoadError();
	if (error.empty()) return;

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
	ImGui::SetNextWindowSize({560.0f, 0.0f}, ImGuiCond_Always);
	if (ImGui::Begin("Load failed", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize))
	{
		ImGui::TextWrapped("%s", error.c_str());
		if (ImGui::Button("Return to title")) SceneManager::Instance().LoadScene<TitleScene>();
	}

	ImGui::End();
}

Scene::MouseCursorMode LoadingScene::GetMouseCursorMode() const
{
	return SceneManager::Instance().IsLoading() ? MouseCursorMode::HiddenFree : MouseCursorMode::VisibleFree;
}
