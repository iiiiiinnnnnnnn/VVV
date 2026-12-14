#include "TitleScene.h"

#include <windows.h>
#include "SceneManager.h"
#include "TestPlayScene.h"
#include "VmdlEditorScene.h"
#include "VstgEditorScene.h"
#include "Rendering/Core/Graphics.h"
#include "UI/WidgetGroup.h"
#include "UI/TitleLogoWidget.h"
#include "UI/MenuButtonWidget.h"
#include "UI/ButtonBarWidget.h"
#include "UI/EventTrigger.h"
#include "UI/BuildingButtonBuilder.h"
#include "UI/ControlPage.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include "Resource/ResourceManager.h"
#include "Gameplay/Stage/StageTitle.h"
#include "Gameplay/Player/DummyPlayer.h"
#include "Gameplay/Actor/DummyAracore.h"

TitleScene::TitleScene() = default;

TitleScene::~TitleScene()
{
	Uninit();
}

void TitleScene::OnInit()
{
	postProcess.SetColorFilterEnabled(false);
	postProcess.vignetteIntensity = 5.0f;
	Game::Graphics& graphics = Game::Graphics::Instance();
	graphics.SetBorderlessFullscreen(true);
	graphics.SetWindowMovementLocked(true);
	showGameEditorGUI = false;
	CreateTitleWorld();
	CreateTitleUI();

	Stage& stage = *currentStage;
	ActorManager& actorManager = stage.GetActorManager();

	// dummy player
	player = std::make_shared<DummyPlayer>();
	player->transform.SetPosition({6.720f, 0.855f, 3.248f});
	player->transform.SetAngle(-24.000f, -104.400f, -2.900f);
	player->Awake();
	actorManager.Register(player);

	// dummy aracore
	aracore = std::make_shared<DummyAracore>(
		Transform::FromPosition({2.355f, 0.22f, 5.316f}));
	aracore->transform.SetRotation(
		Quaternion::CreateFromYawPitchRoll(RAD(114.9f), 0, 0));
	aracore->Awake();
	actorManager.Register(aracore);
}

void TitleScene::CreateTitleUI()
{
	titleHud = std::make_shared<WidgetGroup>(
		"HUD / Title Menu");

	// ボタン汎用背景バー
	buttonBarWidget = titleHud->AddChild(
		std::make_shared<ButtonBarWidget>("ButtonBarWidget"));

	// 全
	mainHud = titleHud->AddChild(std::make_shared<WidgetGroup>("MainHUD"));

	// 通常ボタン
	buttonsHud = mainHud->AddChild(std::make_shared<WidgetGroup>("ButtonsHUD"));
	buttonsHud->rect.FromPosition({0, 45.0f});

	// デバッグボタン
	debugsHud = mainHud->AddChild(std::make_shared<WidgetGroup>("DebugsHUD"));
	debugsHud->rect.position = {1672.0f, 14.0f};
	debugsHud->rect.size = {1920.0f, 1080.0f};

	// タイトルロゴ
	titleLogo = titleHud->AddChild(std::make_shared<TitleLogoWidget>(
		"TitleLogoWidget", "Resources/UI/titleLogo.png"));

	// メインメニューのボタンを作成
	const BuildingButtonBuilder mainButtons(buttonsHud.get(), {
		{"PLAY", [this] { OnMenuSelected(MenuAction::Play); }},
		{"CONTROL", [this] { OnMenuSelected(MenuAction::Control); }},
		{"EXIT", [this] { OnMenuSelected(MenuAction::Exit); }}
	}, buttonBarWidget);
	menuButtons = mainButtons.GetButtons();

	// デバッグメニューのボタンを作成
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
	const BuildingButtonBuilder developmentButtons(debugsHud.get(), {
		{"VMDL EDITOR", [this] { OnMenuSelected(MenuAction::VmdlEditor); }},
		{"VSTG EDITOR", [this] { OnMenuSelected(MenuAction::VstgEditor); }},
		{"RESOURCES", [this] { OnMenuSelected(MenuAction::Resources); }}
	});
	for (const auto& button : developmentButtons.GetButtons())
	{
		button->GetComponent<EventTrigger>()->SetNavigation(UINavigation::Automatic);
		menuButtons.push_back(button);
	}
#endif

	// コントローラー説明用HUD
	controlPage = titleHud->AddChild(std::make_shared<ControlPage>(
		"ControlHUD", [this] { SetMenuPage(MenuPage::Main); }, buttonBarWidget));

	// 初期状態はメインメニューを表示する。
	SetMenuPage(MenuPage::Main);

	// メインメニューは中央へ縦に並べ、開発用メニューは左下に配置する。
	for (size_t i = 0; i < menuButtons.size(); ++i)
	{
		const auto& button = menuButtons[i];
		if (!button->GetAutoLayout()) continue;
		const bool developmentButton = i >= 3;
		const Vector2 positions[] = {
			// play control exit
			{960.0f, 850.0f}, {960.0f, 889.0f}, {960.0f, 928.0f},
			// vmdl vstg resource
			{155.0f, 959.0f}, {155.0f, 992.0f}, {155.0f, 1028.0f}
		};
		if (!developmentButton)
		{
			BuildingButtonBuilder::LayoutMainButton(*button, positions[i]);
			continue;
		}
		const float scale = 0.25f;
		button->rect.position = positions[i];
		button->rect.angle = 0.0f;
		button->rect.size = Vector2(793.0f, 178.0f);
		button->rect.scale = {scale, scale};
		button->rect.anchor = {0.5f, 0.5f};
		button->SetFontSize(65.0f);
		button->SetTextAngle(0.0f);
		button->SetOffset(Vector2::Zero);
		button->SetAlignment(UITextAlignment::Center);
	}

	// ボタンバーは最初に選択されるボタンの位置に配置する。
	buttonBarWidget->SetScreenPosition(menuButtons.front()->GetWorldCenter());
	FollowButtonBar(*menuButtons.front());

	widgetManager.Register(titleHud);
}

void TitleScene::SetButtonsInteractable(bool interactable)
{
	for (const auto& button : menuButtons)
		button->GetComponent<EventTrigger>()->SetInteractable(interactable);
}

void TitleScene::SetMenuPage(MenuPage page)
{
	menuPage = page;
	titleLogo->SetActive(page == MenuPage::Main);
	mainHud->SetActive(page == MenuPage::Main);
	controlPage->SetOpen(page == MenuPage::Control);
	buttonBarWidget->SetActive(page == MenuPage::Main || page == MenuPage::Control);
	SetButtonsInteractable(!showGameEditorGUI && !loadRequested && !exitRequested && page == MenuPage::Main);
	if (page == MenuPage::Main && !menuButtons.empty())
	{
		menuButtons.front()->GetComponent<EventTrigger>()->Select();
		FollowButtonBar(*menuButtons.front());
	}
}

void TitleScene::FollowButtonBar(const LabelButton& button)
{
	buttonBarWidget->Follow(button);
}

void TitleScene::DrawResources()
{
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
	if (menuPage != MenuPage::Resources) return;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	// リソース設定ウィンドウ：作業領域からの相対位置とサイズ比率。
	ImGui::SetNextWindowPos(viewport->WorkPos, ImGuiCond_Always);
	ImGui::SetNextWindowSize(viewport->WorkSize, ImGuiCond_Always);
	constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
	if (ImGui::Begin("Resources", nullptr, flags))
	{
		if (ImGui::Button("戻る")) SetMenuPage(MenuPage::Main);
		else ResourceManager::Instance().DrawGUI();
	}
	ImGui::End();
#endif
}

void TitleScene::OnMenuSelected(MenuAction action)
{
	if (showGameEditorGUI || loadRequested || exitRequested || menuPage != MenuPage::Main) return;

	switch (action)
	{
		case MenuAction::Play:
		{
			loadRequested = true;
			MenuButtonWidget::PlayClickSound();
			break;
		}
		case MenuAction::Control:
		{
			SetMenuPage(MenuPage::Control);
			MenuButtonWidget::PlayClickSound();
			break;
		}
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
		case MenuAction::Resources:
		{
			ResourceManager::Instance().ReloadResourceList();
			SetMenuPage(MenuPage::Resources);
			MenuButtonWidget::PlayClickSound();
			break;
		}
		case MenuAction::VmdlEditor:
		{
			loadRequested = SceneManager::Instance().LoadScene<VmdlEditorScene>();
			break;
		}
		case MenuAction::VstgEditor:
		{
			loadRequested = SceneManager::Instance().LoadScene<VstgEditorScene>();
			break;
		}
#endif
		case MenuAction::Exit:
		{
			RequestExit();
			break;
		}
	}
}

void TitleScene::CreateTitleWorld()
{
	auto stageTitle = std::make_unique<StageTitle>();
	stageTitle->Awake();

	currentStage = std::move(stageTitle);
}

void TitleScene::RequestExit()
{
	if (exitRequested) return;
	exitRequested = true;

	// quit
	PostMessageW(Game::Graphics::Instance().GetWindowHandle(), WM_CLOSE, 0, 0);
}

void TitleScene::OnUpdate()
{
	SetButtonsInteractable(!showGameEditorGUI && !loadRequested && !exitRequested && menuPage == MenuPage::Main);

	if (loadRequested)
	{
		waitTimer += Game::Time::deltaTime;
		if (waitTimer > 1.0f)
		{
			SceneManager::Instance().LoadScene<TestPlayScene>();
		}
	}
}

void TitleScene::OnDrawGUI()
{
	DrawResources();
}

bool TitleScene::UsesGameDebugGUI() const
{
	return menuPage != MenuPage::Resources;
}
