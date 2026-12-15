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
#include "UI/ResourcePage.h"
#include "UI/DissolveWidget.h"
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

	dissolveWidget = std::make_shared<DissolveWidget>("Title Dissolve");
	dissolveWidget->SetAutoLayout(false);
	dissolveWidget->SetUseTextureAlpha(false);
	dissolveWidget->CutOffAutoRenderFunction(true);
	widgetManager.Register(dissolveWidget);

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
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
		{"[VMDL EDITOR]", [this] { OnMenuSelected(MenuAction::VmdlEditor); }},
		{"[VSTG EDITOR]", [this] { OnMenuSelected(MenuAction::VstgEditor); }},
		{"[RESOURCE]", [this] { OnMenuSelected(MenuAction::Resources); }},
#endif
		{"EXIT", [this] { OnMenuSelected(MenuAction::Exit); }}
	}, buttonBarWidget);
	menuButtons = mainButtons.GetButtons();

	// 初期状態はメインメニューを表示する。
	SetMenuPage(MenuPage::Main);

#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
	for (size_t i = 0; i < menuButtons.size(); ++i)
	{
		const auto& button = menuButtons[i];
		if (!button->GetAutoLayout()) continue;

		if (i == 0 || i == 1 || i == 5)
		{
			BuildingButtonBuilder::LayoutMainButton(*button, {960.0f, 850.0f + 39 * ((i == 5) ? 3 : i)});
		}
		else
		{
			float x[] = {0, 0, 744.0f, 960.0f, 1177.0f, 0};
			BuildingButtonBuilder::LayoutMainButton(*button, {x[i], 850.0f + 39 * 2});
			button->rect.size.x = 1070.0f;
		}
	}
#else
	{
		for (size_t i = 0; i < menuButtons.size(); ++i)
		{
			const auto& button = menuButtons[i];
			if (!button->GetAutoLayout()) continue;

			BuildingButtonBuilder::LayoutMainButton(*button, {960.0f, 850.0f + 39 * i});
		}
	}
#endif

	// ボタンバーは最初に選択されるボタンの位置に配置する。
	buttonBarWidget->SetScreenPosition(menuButtons.front()->GetWorldCenter());
	FollowButtonBar(*menuButtons.front());

	titleHud->CutOffAutoRenderFunction(true);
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
	if (controlPage)
	{
		controlPage->Destroy();
		controlPage.reset();
	}
	if (resourcePage)
	{
		resourcePage->Destroy();
		resourcePage.reset();
	}
	if (page == MenuPage::Resources)
	{
		resourcePage = titleHud->AddChild(std::make_shared<ResourcePage>(
			"ResourceHUD", [this] { SetMenuPage(MenuPage::Main); }, buttonBarWidget));
	}
	if (page == MenuPage::Control)
	{
		controlPage = titleHud->AddChild(std::make_shared<ControlPage>(
			"ControlHUD", [this] { SetMenuPage(MenuPage::Main); }, buttonBarWidget));
	}
	buttonBarWidget->SetActive(true);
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

	stageTitle->CutOffAutoRenderFunction(true);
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
	SetButtonsInteractable(
		!showGameEditorGUI &&
		!loadRequested &&
		!exitRequested &&
		menuPage == MenuPage::Main);

	if (loadRequested)
	{
		waitTimer += Game::Time::unscaledDeltaTime;
		dissolveWidget->SetDissolveAmount(waitTimer);
		if (waitTimer > 1.0f)
		{
			SceneManager::Instance().LoadScene<TestPlayScene>();
		}
	}
}

void TitleScene::OnRender(RenderContext& rc)
{
	auto* dc = rc.deviceContext;
	auto* sceneBuffer = rc.graphics->GetFrameBuffer(Game::FrameBufferId::Scene);
	const UINT width = sceneBuffer->GetWidth();
	const UINT height = sceneBuffer->GetHeight();
	if (!width || !height) return;
	if (!renderTexture || renderTexture->GetWidth() != width || renderTexture->GetHeight() != height)
	{
		renderTexture = std::make_unique<RenderTarget>(
			rc.graphics->GetDevice(), width, height, DXGI_FORMAT_R16G16B16A16_FLOAT);
		Microsoft::WRL::ComPtr<ID3D11Resource> resource;
		renderTexture->GetSRV()->GetResource(resource.GetAddressOf());
		Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
		resource.As(&texture);
		D3D11_TEXTURE2D_DESC desc{};
		texture->GetDesc(&desc);
		dissolveWidget->SetTexture(std::make_shared<Texture>(renderTexture->GetSRV(), desc));
	}
	dissolveWidget->rect.size = {static_cast<float>(width), static_cast<float>(height)};

	const auto previousOutput = RenderOutput::CaptureOutput(dc);
	sceneBuffer->Clear(dc);
	rc.depthTarget->Clear(dc, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	RenderOutput::Bind(dc, sceneBuffer, rc.depthTarget, false);
	RenderWorld(rc);

	renderTexture->Clear(dc, 0, 0, 0, 0);
	RenderSceneOutput(rc, renderTexture.get());
	titleHud->Render(rc);
	rc.graphics->GetSpriteRenderer()->Render(rc);
	RenderOutput::RestoreOutput(dc, previousOutput);

	auto* displayBuffer = rc.graphics->GetFrameBuffer(Game::FrameBufferId::Display);
	displayBuffer->Clear(dc);
	RenderOutput::Bind(dc, displayBuffer, nullptr, false);
	dissolveWidget->Render(rc);
	rc.graphics->GetSpriteRenderer()->Render(rc);
}

void TitleScene::OnDrawGUI()
{
	if (resourcePage) resourcePage->DrawWindow();
}

bool TitleScene::UsesGameDebugGUI() const
{
	return menuPage != MenuPage::Resources;
}
