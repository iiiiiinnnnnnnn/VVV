#include "TestPlayScene.h"

#include <ProfileKit/ProfileKit.h>
#include <format>
#include <InputKit/InputKit.h>

#include "Application/Time/GameTime.h"
#include "Audio/SoundSystem.h"
#include "Gameplay/Actor/Aracore.h"
#include "Gameplay/Camera/FreeCameraController.h"
#include "Gameplay/Camera/MovieCameraController.h"
#include "Gameplay/Camera/ThirdPersonCameraController.h"
#include "Gameplay/Player/LocalPlayer.h"
#include "Gameplay/Player/LocalPlayerInput.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "TimeScaleController.h"
#include "PostProcessController.h"
#include "Gameplay/Stage/Stage01.h"
#include "Rendering/Core/Graphics.h"
#include "UI/BossBarWidget.h"
#include "UI/GaugeWidget.h"
#include "UI/WidgetGroup.h"
#include "UI/TextWidget.h"
#include "UI/PauseMenuWidget.h"
#include "Gameplay/Actor/Deer.h"
#include "Gameplay/Actor/Crystal.h"
#include "Rendering/Component/Terrain.h"
#include "UI/WidgetShadow.h"
#include "UI/CmdActionWidget.h"
#include "Physics/Collider/CharacterController.h"
#include "UI/ColorWidget.h"

TestPlayScene::TestPlayScene() = default;

void TestPlayScene::OnInit()
{
	PROFILE_FUNCTION();
	Game::Graphics& graphics = Game::Graphics::Instance();
	graphics.SetBorderlessFullscreen(true);
	graphics.Set_windowMovementLocked(true);
	showGameEditorGUI = false;

	const float screenWidth = Game::Graphics::ScreenWidth;
	const float screenHeight = Game::Graphics::ScreenHeight;

	OutputDebugStringA("[SceneLoad] Player constructor\n");
	// ステージ作成に必要なため、プレイヤーは先に作って後で登録する
	player = std::make_shared<LocalPlayer>();
	OutputDebugStringA("[SceneLoad] Player::Awake\n");
	player->Awake();
	OutputDebugStringA("[SceneLoad] Player ready\n");
	playerCC = player->GetComponent<CharacterController>();

	OutputDebugStringA("[SceneLoad] Stage01 constructor\n");
	currentStage = std::make_unique<Stage01>(player.get());
	OutputDebugStringA("[SceneLoad] Stage01::Awake\n");
	currentStage->Awake();
	OutputDebugStringA("[SceneLoad] Stage01 ready\n");

	Stage& stage = *currentStage;
	Camera* camera = stage.GetActiveCamera();
	Actor* cameraActor = stage.GetDefaultCameraActor();

	Actor::Register(player);
	camera->SetPerspectiveFov(DirectX::XMConvertToRadians(45), screenWidth / screenHeight, 0.1f, 1000.0f);
	camera->SetLookAt({0, 3, 5}, {0, 0, 0}, {0, 1, 0});

	thirdPersonCamera = cameraActor->AddComponent<ThirdPersonCameraController>(player.get());
	player->Set_cameraController(thirdPersonCamera);
	FreeCameraController* freeCamera = cameraActor->AddComponent<FreeCameraController>();
	freeCamera->Set_active(false);
	movieCamera = cameraActor->AddComponent<MovieCameraController>();

	// 画面単位のWidgetだけをManagerへ登録する
	gameHud = std::make_shared<WidgetGroup>("HUD / Gameplay");
	playerHudGroup = std::make_shared<WidgetGroup>("Player UI");
	bossHudGroup = std::make_shared<WidgetGroup>("Boss UI");
	gameHud->AddChild(playerHudGroup);
	gameHud->AddChild(bossHudGroup);

	// ジャスト回避したときのボタン
	cmdBtnWidget = std::make_shared<CmdActionWidget>(
		"CmdActionWidget", "Resources/UI/dissolve_animation.png", CmdActionWidget::ActionBtns::B, player.get(), camera);
	gameHud->AddChild(cmdBtnWidget);

	// ムービー用
	movieCmdWidget = std::make_shared<CmdActionWidget>("Movie QTE", "Resources/UI/dissolve_animation.png",
		CmdActionWidget::ActionBtns::B, player.get(), camera, Vector2{140, 140});
	movieCmdWidget->SetExternalPrompt(0.0f, 0.0f);
	Widget::Register(movieCmdWidget);

	playerHealthGauge = std::make_shared<GaugeWidget>("Player Health Gauge");
	playerHealthGauge->rect.angle = -90.0f;
	playerHealthGauge->rect.size = {222.0f, 25.0f};
	playerHealthGauge->rect.scale = {1.0f, 1.0f};
	playerHealthGauge->Set_smoothingSpeed(4.5f);
	playerHealthGauge->SetVisibility(false);
	playerHealthGauge->rect.anchor = {0.5f, 0.0f};
	playerHudGroup->AddChild(playerHealthGauge);

	// ボスバー
	bossBar = std::make_shared<BossBarWidget>("Boss Bar");
	bossHudGroup->AddChild(bossBar);
	Widget::Register(gameHud);

	for (auto* boss : Actor::FindAll<Aracore>()) boss->SetBossBar(bossBar.get());

	// ポーズ画面の内部状態とWidgetはPauseMenu自身が管理する
	auto ownedPauseMenu = std::make_shared<PauseMenuWidget>(
		"HUD / Pause Menu", [this](bool paused) { OnPauseChanged(paused); }, [this] { ReturnToTitle(); });
	pauseMenu = ownedPauseMenu.get();
	Widget::Register(std::move(ownedPauseMenu));

#ifndef _RELEASE // ちょうデバッグ
	developText = std::make_shared<TextWidget>("DevHelp",
		"※デバッグ/デベロップビルドです\r\n"
		"\r\n"
		"[1] Deerを出現させる\r\n"
		"[2] クリスタルを出現させる\r\n"
		"[3] Aracoreを出現させる\r\n"
		"[4] プレイヤーボスの間にTP\r\n"
		"[5] プレイヤーにダメージ\r\n"
		"[6] プレイヤーを回復\r\n"
		"[7] すべての敵に致死ダメージ\r\n"
		"[8] すべてのクリスタルを破壊\r\n"
		"[9] この位置にデカールを設置\r\n"
		"[0] 空中浮遊\r\n"
		"[F] フォグを表示/非表示\r\n"
		"[G] 草マップを表示/非表示\r\n"
		"[F1] カーソルをロック/解除\r\n"
		"[F2] ゲーム内エディタ表示/非表示\r\n"
		"[F3] デバッグ表示/非表示\r\n"
		"[F4] ゲーム時間を停止（右クリック＋WASDQEで移動）\r\n"
		"[F5] ゲーム時間を再開\r\n"
		"[F6] ムービーカメラ・タイムライン編集\r\n"
		"[F7] この文字を表示/非表示",
		22.0f, "NotoSansJP");
	developText->AddComponent<WidgetShadow>(Vector2(2.0f, 2.0f), Color(0.0f, 0.0f, 0.0f, 1.0f));
	developText->rect.position = {1525.1f, 382.0f};
	developText->rect.size = {499.200f, 864.000f};
	developText->rect.anchor = Vector2::Zero;
	gameHud->AddChild(developText);
#endif

	// 操作確認画面
	xboxControllerWidget = std::make_shared<XboxControllerWidget>(
		"XboxControllerWidget", player, DefaultXboxControllerPos + Vector2(0, 400.0f), Vector2{0.4f, 0.4f});
	gameHud->AddChild(xboxControllerWidget);

	scoreText = std::make_shared<TextWidget>("Score", "TIME: 00:00:00", 25.0f, "Isometra");
	scoreText->AddComponent<WidgetShadow>(Vector2(2.0f, 2.0f), Color(0.0f, 0.0f, 0.0f, 1.0f));
	scoreText->rect.position = {0.0f, 500.0f};
	scoreText->rect.size = {1920.0f, 1080.0f};
	scoreText->rect.anchor = Vector2::Zero;
	scoreText->Set_alignment(UITextAlignment::Center);
	gameHud->AddChild(scoreText);

	scoreTimer = 0.0f;
}

TestPlayScene::~TestPlayScene()
{
	Uninit();
}

void TestPlayScene::OnUninit()
{
	if (movieCmdWidget) movieCmdWidget->ResetPrompt();
	if (movieCamera) movieCamera->End();
	Game::Time::paused = false;
	SoundSystem::Instance().SetPaused(false);
	if (currentStage)
	{
		for (Actor* actor : currentStage->Get_actorManager().GetActors())
		{
			Aracore* boss = dynamic_cast<Aracore*>(actor);
			if (boss) boss->SetBossBar(nullptr);
		}
	}

	Game::Graphics::Instance().Set_windowMovementLocked(false);
}

void TestPlayScene::OnMovieQteResult(bool success)
{
	// キーン
	if (success) SoundSystem::Instance().Play("SE/Player/pl_justdodge");
	// QTEの確定結果をシーン側で受け取り、表示やゲーム固有の演出を行う
	if (!movieCmdWidget) return;

	movieCmdWidget->SetExternalPrompt(0.0f, 0.0f);
	if (success) movieCmdWidget->PlaySuccess();
}

void TestPlayScene::OnPauseChanged(bool paused)
{
	Game::Time::paused = paused;
	SoundSystem::Instance().SetPaused(paused);
	if (!paused) InputKit::InputSystem::Instance().SuppressGameplayInput(2);

	if (paused)
	{
		Set_hudMouseCursorMode(MouseCursorMode::VisibleFree);
	}
	else
	{
		ClearHudMouseCursorMode();
	}
}

void TestPlayScene::ReturnToTitle()
{
	if (pauseMenu) pauseMenu->SetPaused(false);
	SceneManager::Instance().LoadScene<TitleScene>();
}

bool TestPlayScene::ShouldUpdateWorld() const
{
	if (moviePreviewTransition || (movieCamera && movieCamera->Is_editing())) return false;

	if (!pauseMenu) return true;

	return !pauseMenu->Is_paused();
}

void TestPlayScene::OnUpdate()
{
	PROFILE_FUNCTION();
	const auto aracores = Actor::FindAll<Aracore>();

	moviePreviewTransition = false;

	// ボス生きている間はタイム加算
	bool bossIsAlive = false;

	for (auto& boss : aracores)
	{
		if (boss->Is_active() && !boss->IsPendingDestroy())
		{
			if (!boss->IsDead())
			{
				bossIsAlive = true;
			}
		}
	}
	if (bossIsAlive)
	{
		scoreTimer += Game::Time::deltaTime;
	}
	if (scoreText)
	{
		scoreText->Set_text(std::format(
			"TIME: {:02}:{:02}:{:02}", int(scoreTimer / 60), int(scoreTimer) % 60, int(scoreTimer * 100) % 100));
	}

	if (movieCmdWidget && (!movieCamera || !movieCamera->Is_editing())) movieCmdWidget->SetExternalPrompt(0.0f, 0.0f);
	if (movieCamera && !movieCamera->Is_editing() && currentStage && player && (!pauseMenu || !pauseMenu->Is_paused()))
	{
		for (Aracore* boss : aracores)
		{
			if (!boss->Is_active() || boss->IsPendingDestroy() || !boss->Is_defeatMovieRequested()) continue;
			if (movieCamera->BeginPlayback(*currentStage, *player, *boss, postProcess))
			{
				boss->ClearDefeatMovieRequest();
				movieBoss = boss;
				if (movieCmdWidget) movieCmdWidget->ResetPrompt();
				if (gameHud) gameHud->Set_active(false);
#ifndef _RELEASE
				if (developText) developText->Set_active(false);
#endif
				if (pauseMenu) pauseMenu->Set_canPause(false);
				return;
			}

			boss->ClearDefeatMovieRequest();
			ImGuiToolKit::Alert(movieCamera->Get_lastError().c_str());
			break;
		}
	}
#ifndef _RELEASE
	if (movieCamera && !movieCamera->Is_runtimePlayback() && ImGui::IsKeyPressed(ImGuiKey_F6, false) &&
		(!pauseMenu || !pauseMenu->Is_paused()))
	{
		if (movieCmdWidget) movieCmdWidget->ResetPrompt();
		if (movieCamera->Is_editing()) movieCamera->End();
		else if (currentStage && player)
		{
			Actor* boss = nullptr;

			for (Aracore* aracore : aracores)
				if (!aracore->IsPendingDestroy())
				{
					boss = aracore;
					break;
				}
			movieCamera->Begin(*currentStage, *player, boss, postProcess);
		}
		if (gameHud) gameHud->Set_active(!movieCamera->Is_editing());
		if (developText) developText->Set_active(!movieCamera->Is_editing() && showDevelopText);
		moviePreviewTransition = true;
		if (pauseMenu) pauseMenu->Set_canPause(false);
		return;
	}
#endif
	if (movieCamera && movieCamera->Is_editing())
	{
		auto* input = player->GetComponent<LocalPlayerInput>();
		const bool qtePressed = input && input->PollAttackButton();
		movieCamera->Tick(qtePressed);
		if (movieCmdWidget)
		{
			const float scale = std::max(Game::Time::scale, 0.01f);
			movieCmdWidget->SetExternalPrompt(
				movieCamera->GetQteRemaining() / scale, movieCamera->GetQteDuration() / scale);
		}

		const auto qteResult = movieCamera->ConsumeQteResult();
		if (qteResult != MovieCameraController::QteResult::None)
			OnMovieQteResult(qteResult == MovieCameraController::QteResult::Success);
		if (!movieCamera->Is_editing() && movieBoss)
		{
			player->FinishMovie();
			TimeScaleController::CancelAll();
			PostProcessController::Instance().Reset();
			if (movieCamera->Get_playbackResult() > 0) movieBoss->CompleteDefeatMovie();
			movieBoss = nullptr;
		}

		moviePreviewTransition = !movieCamera->Is_editing();
		if (gameHud) gameHud->Set_active(!movieCamera->Is_editing());
#ifndef _RELEASE
		if (developText) developText->Set_active(!movieCamera->Is_editing() && showDevelopText);
#endif
		if (pauseMenu) pauseMenu->Set_canPause(false);
		return;
	}
#ifndef _RELEASE // ちょうデバッグ
	if (ImGui::IsKeyPressed(ImGuiKey_F7))
	{
		showDevelopText = !showDevelopText;
		developText->Set_active(showDevelopText);
	}
	// F2デバッグ画面操作中は不可
	if (!showGameEditorGUI)
	{
		// 雑魚敵召喚
		if (ImGui::IsKeyPressed(ImGuiKey_1))
		{
			Actor::Create<Deer>(Transform::FromPosition(player->transform.position + Vector3(0, 3.0f, 0)));
		}
		// クリスタル召喚
		if (ImGui::IsKeyPressed(ImGuiKey_2))
		{
			Actor::Create<Crystal>(Transform::FromPosition(player->transform.position + Vector3(0, 0.0f, 0)));
		}
		// ボス召喚
		if (ImGui::IsKeyPressed(ImGuiKey_3))
		{
			Actor::Create<Aracore>(player.get(),
				Transform::FromPosition(player->transform.position + Vector3(0, 3.0f, 0)),
				currentStage->GetComponent<Terrain>());
		}
		// プレイヤーTP
		if (ImGui::IsKeyPressed(ImGuiKey_4))
		{
			player->GetComponent<CharacterController>()->SetPosition(7.0f, 10.0f, 7.0f);
		}
		// プレイヤーダメージ
		if (ImGui::IsKeyPressed(ImGuiKey_5))
		{
			player->TakeDamage(DamageData{.damage = 50.0f});
		}
		// プレイヤー回復
		if (ImGui::IsKeyPressed(ImGuiKey_6))
		{
			player->Heal(player->Get_maxLife());
		}
		// エネミー全滅
		if (ImGui::IsKeyPressed(ImGuiKey_7))
		{
			for (auto& enem : Actor::FindAllByTag("Enemy"))
			{
				reinterpret_cast<Entity*>(enem)->TakeDamage(DamageData{.damage = 1000000.0f, .specialAttack = true});
			}
		}
		// クリスタル破壊
		if (ImGui::IsKeyPressed(ImGuiKey_8))
		{
			for (auto& enem : Actor::FindAllByTag("Crystal"))
			{
				reinterpret_cast<Entity*>(enem)->TakeDamage(DamageData{.damage = 1000000.0f, .specialAttack = true});
			}
		}
		// デカール
		if (ImGui::IsKeyPressed(ImGuiKey_9))
		{
			Transform transform;
			transform.SetPosition(player->transform.position);
			transform.SetScale(10.0f, 1.0f, 10.0f);
			transform.Set_angle(player->transform.rotation.ToEuler());

			auto terrain = currentStage->GetComponent<Terrain>();
			if (terrain) terrain->AddDecal("break", transform, 1.0f);
		}
		// 空中浮遊
		if (ImGui::IsKeyDown(ImGuiKey_0))
		{
			if (auto c = player->GetComponent<CharacterController>())
			{
				c->Move({0, 50.0f * Game::Time::deltaTime, 0});
			}
		}
	}
#endif

	// スポナーが後から生成したボスにもHUDを接続する
	if (currentStage && bossBar)
	{
		for (Aracore* boss : aracores) boss->SetBossBar(bossBar.get());
	}

	const bool playerDead = player && player->IsDead();
	if (pauseMenu)
	{
		pauseMenu->Set_canPause(!playerDead);
		if (playerDead && pauseMenu->Is_paused()) pauseMenu->SetPaused(false);
	}

	if (!player || !playerHealthGauge) return;

	const float maximumLife = player->Get_maxLife();
	playerHealthGauge->SetValue(maximumLife > 0 ? std::clamp(player->Get_life() / maximumLife, 0.0f, 1.0f) : 0.0f);

	// とある地点でxboxコントローラーの操作UIを隠す

	// とあるエリアのベクトル
	Transform hideArea = Transform::FromPosition({54.633f, 5.659f, 0.704f});
	hideArea.Set_angle(7.4f, -56.15f, 0);

	auto areaVec = hideArea.GetMatrix();

	// プレイヤーのベクトル
	auto plVec = player->Get_transform()->GetMatrix();

	// 裏表計算
	float omote = (plVec * areaVec.Invert()).m[3][2];
	const float HideSpeed = 4.0f;
	const float blend = std::clamp(Game::Time::unscaledDeltaTime * HideSpeed, 0.0f, 1.0f);
	if (omote > 0)
	{
		// 隠す
		xboxControllerWidget->rect.position =
			Vector2::Lerp(xboxControllerWidget->rect.position, DefaultXboxControllerPos + Vector2(0, 400.0f), blend);
	}
	else
	{
		// 出す
		xboxControllerWidget->rect.position =
			Vector2::Lerp(xboxControllerWidget->rect.position, DefaultXboxControllerPos + Vector2(0, 0), blend);
	}

	player->Set_tutorial(omote <= 0);
}

void TestPlayScene::OnDrawGUI()
{
	if (movieCamera && movieCamera->Is_editing()) return;

	if (currentStage && ImGui::CollapsingHeader("ステージ設定")) currentStage->DrawGUI();

	if (ImGui::Button((const char*)"シーンを再読み込み"))
	{
		SceneManager::Instance().LoadScene<TestPlayScene>();
	}
}

Scene::MouseCursorMode TestPlayScene::GetMouseCursorMode() const
{
	return movieCamera && movieCamera->Is_editing() ? MouseCursorMode::VisibleFree : MouseCursorMode::HiddenLocked;
}

/* ムービーの再生中は
* ゲーム内デバッグGUI
* ワールドエフェクト
* ポストエフェクト
* を無効化
*/
bool TestPlayScene::UsesGameDebugGUI() const
{
	return !movieCamera || !movieCamera->Is_editing();
}

bool TestPlayScene::ShouldRenderWorldEffects() const
{
	return !movieCamera || !movieCamera->Is_editing();
}

void TestPlayScene::OnRender(RenderContext& rc)
{
	if (Game::Time::scale <= 0) return;

	if (!player || !playerHealthGauge || !rc.camera) return;

	// 描画中のノードの位置を、そのフレームのカメラで画面座標へ変換する
	const Vector3 gaugePosition = player->GetHPGaugePosition();
	Vector2 position;

	const bool visible =
		WorldToScreen(gaugePosition, rc.camera->GetViewProjection(), Game::Graphics::GetScreenSize(), position);
	playerHealthGauge->SetVisibility(player->IsInBattle() && visible);
	if (visible)
	{
		// 基準ノードが奥に行けば行くほど小さくなる
		const Vector3 offset = gaugePosition - rc.camera->GetEye();

		const float depth = offset.Dot(rc.camera->GetFront());
		const float scale = 4.0f / std::max(depth, 0.1f);

		playerHealthGauge->rect.scale = {scale, scale};
		// 本体からの距離も同じ割合で縮め、バーだけ左へ取り残されるのを防ぐ
		playerHealthGauge->SetScreenPosition(position + Vector2(-105.0f, 45.0f) * scale);
	}
}

void TestPlayScene::OnDrawOverlayGUI()
{
	if (movieCamera) movieCamera->DrawEditor();
}

void TestPlayScene::ConfigurePostProcess(Game::PostProcess& value)
{
	if (movieCamera) movieCamera->ApplyPostEffects(value);
}

bool TestPlayScene::ShouldApplyGameplayPostEffects() const
{
	return !movieCamera || !movieCamera->Is_editing();
}
