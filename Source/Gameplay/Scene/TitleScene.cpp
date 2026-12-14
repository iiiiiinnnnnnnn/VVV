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
#include "UI/WidgetShadow.h"
#include "UI/XboxControllerWidget.h"
#include <InputKit/InputKit.h>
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
	Camera* camera = stage.GetActiveCamera();
	Actor* cameraActor = stage.GetDefaultCameraActor();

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
	menuButtons.clear();
	titleHud = std::make_shared<WidgetGroup>(
		"HUD / Title Menu");

	mainHud = std::make_shared<WidgetGroup>("MainHUD");
	titleHud->AddChild(mainHud);

	buttonsHud = std::make_shared<WidgetGroup>("ButtonsHUD");
	buttonsHud->rect.FromPosition({0, 45.0f});
	mainHud->AddChild(buttonsHud);

	debugsHud = std::make_shared<WidgetGroup>("DebugsHUD");
	debugsHud->rect.position = {1672.0f, 14.0f};
	debugsHud->rect.size = {1920.0f, 1080.0f};
	mainHud->AddChild(debugsHud);

	// 選択中の行へ移動する横長の帯。ボタンより先に描画する。
	buttonBarWidget = buttonsHud->AddChild(std::make_shared<ButtonBarWidget>(
		"ButtonBarWidget"));

	titleLogo = titleHud->AddChild(std::make_shared<TitleLogoWidget>(
		"TitleLogoWidget", "Resources/UI/titleLogo.png"));

	// ゲーム用ボタン
	struct ButtonDefinition
	{
		const char* label;
		MenuAction action;
	};
	const ButtonDefinition menuItems[] = {
		{"PLAY",         MenuAction::Play},
		{"CONTROL",      MenuAction::Control},
		{"EXIT",         MenuAction::Exit},
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
		{"VMDL EDITOR",  MenuAction::VmdlEditor},
		{"VSTG EDITOR",  MenuAction::VstgEditor},
		{"RESOURCES",    MenuAction::Resources},
#endif
	};
	for (const auto& item : menuItems)
	{
		const auto onActivated = [this, action = item.action] {
			OnMenuSelected(action);
		};

		std::shared_ptr<LabelButton> button;

		if (item.action == MenuAction::Play
			|| item.action == MenuAction::Control
			|| item.action == MenuAction::Exit
			)
		{
			button = std::make_shared<LabelButton>(item.label, item.label, 161.0f);
			auto* trigger = button->AddComponent<EventTrigger>();
			trigger->SetNavigation(UINavigation::Vertical);
			trigger->SetWrapNavigation(true);
			trigger->SetInteractable(false);
			trigger->AddActivationListener(onActivated);

			button->SetText(item.label);
			button->SetFont("Cinzel");
			button->AddComponent<WidgetShadow>();

			buttonsHud->AddChild(button);
		}
		else
		{
			button = std::make_shared<LabelButton>(item.label, item.label, 42.0f);
			auto* trigger = button->AddComponent<EventTrigger>();
			trigger->SetNavigation(UINavigation::Automatic);
			trigger->SetWrapNavigation(true);
			trigger->SetInteractable(false);
			trigger->AddActivationListener(onActivated);

			button->SetText(item.label);
			button->SetFont("Cinzel");
			button->AddComponent<WidgetShadow>();

			debugsHud->AddChild(button);
		}

		// キーボード・パッドの選択とマウスのホバーに追従する。
		const bool primaryButton = item.action == MenuAction::Play ||
			item.action == MenuAction::Control || item.action == MenuAction::Exit;
		if (primaryButton)
		{
			const auto followButton = [this, target = button.get()](UIEventData&) {
				buttonBarWidget->Follow(target->rect.position);
			};
			auto* trigger = button->GetComponent<EventTrigger>();
			trigger->AddListener(EventTriggerType::Select, followButton);
			trigger->AddListener(EventTriggerType::PointerEnter, followButton);
		}
		menuButtons.push_back(button);
	}

	controlHud = titleHud->AddChild(std::make_shared<WidgetGroup>("ControlHUD"));
	xboxControllerWidget = controlHud->AddChild(std::make_shared<XboxControllerWidget>(
		"XboxControllerWidget", std::weak_ptr<Object>{}, Vector2{50.0f, 73.0f}, Vector2::One));
	controlBackButton = controlHud->AddChild(std::make_shared<LabelButton>("ControlBack", "BACK", 42.0f));
	controlBackButton->SetFont("Cinzel");
	controlBackButton->rect.position = {260.0f, 972.0f};
	controlBackButton->rect.size = {400.0f, 70.0f};
	controlBackButton->rect.anchor = {0.5f, 0.5f};
	controlBackButton->SetAlignment(UITextAlignment::Center);
	controlBackButton->AddComponent<WidgetShadow>();
	auto* backTrigger = controlBackButton->AddComponent<EventTrigger>();
	backTrigger->SetNavigation(UINavigation::Vertical);
	backTrigger->AddActivationListener([this] {
		SetMenuPage(MenuPage::Main);
		MenuButtonWidget::PlayClickSound();
	});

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
		const Vector2 sizes[] = {
			{1920.0f, 195.0f}, {1920.0f, 195.0f}, {1920.0f, 195.0f}
		};
		const float scale = developmentButton ? 0.25f : 0.2f;
		button->rect.position = positions[i];
		button->rect.angle = 0.0f;
		button->rect.size = developmentButton ? Vector2(793.0f, 178.0f) : sizes[i];
		button->rect.scale = {scale, scale};
		button->rect.anchor = {0.5f, 0.5f};
		button->SetFontSize(developmentButton ? 65.0f : 161.0f);
		button->SetTextAngle(0.0f);
		button->SetOffset(Vector2::Zero);
		button->SetAlignment(UITextAlignment::Center);
	}
	buttonBarWidget->rect.position = menuButtons.front()->rect.position;
	buttonBarWidget->Follow(menuButtons.front()->rect.position);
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
	controlHud->SetActive(page == MenuPage::Control);
	auto* backTrigger = controlBackButton->GetComponent<EventTrigger>();
	backTrigger->SetInteractable(page == MenuPage::Control);
	if (page == MenuPage::Control)
	{
		backTrigger->SetInputDelay(0.12f);
		backTrigger->Select();
	}
	SetButtonsInteractable(!showGameEditorGUI && !loadRequested && !exitRequested && page == MenuPage::Main);
	if (page == MenuPage::Main && !menuButtons.empty()) menuButtons.front()->GetComponent<EventTrigger>()->Select();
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

	if (menuPage == MenuPage::Control
		&& InputKit::InputSystem::Instance().IsDown("UIInput/Cancel"))
		SetMenuPage(MenuPage::Main);
}

void TitleScene::OnDrawGUI()
{
	DrawResources();
}

bool TitleScene::UsesGameDebugGUI() const
{
	return menuPage != MenuPage::Resources;
}
