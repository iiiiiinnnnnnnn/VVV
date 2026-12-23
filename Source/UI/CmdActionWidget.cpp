#include "CmdActionWidget.h"

#include "DissolveWidget.h"
#include "EffectWidget.h"

#include "Application/Time/GameTime.h"
#include "Core/Foundation/Easing.h"
#include "Gameplay/Camera/Camera.h"
#include "Gameplay/Player/Player.h"
#include "Rendering/Core/Graphics.h"

CmdActionWidget::CmdActionWidget(const std::string& name, const std::string& maskPath, ActionBtns btn, Player* player,
	Camera* camera, const Vector2& defaultSize)
	: WidgetGroup(name), button(btn), maskPath(maskPath), player(player), camera(camera), defaultSize(defaultSize)
{
	rect.size = defaultSize;
	rect.anchor = {0.5f, 0.5f};
}

void CmdActionWidget::OnAwake()
{
	const char* texturePath;
	switch (button)
	{
	case ActionBtns::A:
		texturePath = "UI/cmdA.png";
		break;

	case ActionBtns::B:
		texturePath = "UI/cmdB.png";
		break;

	case ActionBtns::X:
		texturePath = "UI/cmdX.png";
		break;

	case ActionBtns::Y:
	default:
		texturePath = "UI/cmdY.png";
		break;
	}

	buttonWidget = std::make_shared<DissolveWidget>("ボタン", maskPath);
	buttonWidget->rect.position = rect.size * 0.5f;
	buttonWidget->rect.size = defaultSize;
	buttonWidget->rect.anchor = {0.5f, 0.5f};
	buttonWidget->Set_texture(texturePath);
	buttonWidget->Set_dissolveMaskScale(1.5f);
	buttonWidget->Set_dissolveSoftness(0.16f);
	buttonWidget->Set_dissolveAmount(1.0f);
	buttonWidget->Set_active(false);
	AddChild(buttonWidget);

	successEffect = std::make_shared<EffectWidget>("成功エフェクト", "button_clicked", 25.0f);
	successEffect->rect.position = rect.size * 0.5f;
	successEffect->rect.size = Vector2::Zero;
	successEffect->Set_useUnscaledTime(externalControl);
	AddChild(successEffect);
}

bool CmdActionWidget::UpdateScreenPosition()
{
	const Vector2 viewportSize(Game::Graphics::ScreenWidth, Game::Graphics::ScreenHeight);

	if (externalControl)
	{
		if (viewportSize.x <= 0.0f || viewportSize.y <= 0.0f) return false;

		return SetScreenPosition(viewportSize * screenPositionRatio);
	}

	if (!player || !camera || !player->Is_active() || player->IsDead()) return false;

	const Vector3 chestPosition = player->transform.position + Vector3(0, 1.5f, 0);
	Vector2 screenPosition;

	if (!WorldToScreen(chestPosition, camera->GetView() * camera->Get_projection(), viewportSize, screenPosition))
		return false;

	if (screenPosition.x < 0.0f || screenPosition.x > viewportSize.x) return false;

	if (screenPosition.y < 0.0f || screenPosition.y > viewportSize.y) return false;

	screenPosition += Vector2(0, -60);

	if (screenPosition.x < 0.0f || screenPosition.x > viewportSize.x) return false;

	if (screenPosition.y < 0.0f || screenPosition.y > viewportSize.y) return false;

	return SetScreenPosition(screenPosition);
}

void CmdActionWidget::UpdateVisibility(bool visible, float deltaTime, float revealDuration)
{
	if (visible != showing)
	{
		showing = visible;
		dissolveStart = buttonWidget->Get_dissolveAmount();
		dissolveTime = 0.0f;
		showTimer = 0.0f;
	}

	if (showing) showTimer += deltaTime;
	dissolveTime += deltaTime;

	const float duration = showing ? revealDuration : hideDuration;
	const float elapsed = showing ? showTimer : dissolveTime;
	const float progress = duration > 0.0f ? std::clamp(elapsed / duration, 0.0f, 1.0f) : 1.0f;
	const float eased = Easing::Evaluate(progress, Easing::Type::InOutSine);

	buttonWidget->Set_dissolveAmount(std::lerp(dissolveStart, showing ? 0.0f : 1.0f, eased));
	buttonWidget->Set_active(showing || buttonWidget->Get_dissolveAmount() < 1.0f);
}

void CmdActionWidget::UpdatePulse()
{
	const float duration = std::max(animDuration, 0.01f);
	scaleTime = std::fmod(scaleTime + Game::Time::unscaledDeltaTime, duration * 2.0f);

	const float progress = 1.0f - std::abs(scaleTime / duration - 1.0f);
	const float eased = Easing::Evaluate(progress, Easing::Type::InOutSine);
	buttonWidget->rect.size = defaultSize * std::lerp(0.85f, 1.15f, eased);
}

void CmdActionWidget::UpdatePrompt(bool onScreen, bool skillActive, float remaining)
{
	if (remaining <= 0.0f)
	{
		HideImmediately();

		return;
	}

	if (skillActive && !showing) continuationDisplayDuration = remaining;

	// 受付時間に合わせて表示と消える速さを変える
	const bool shortWindow = externalControl || skillActive;
	const float duration = externalControl ? externalDuration : continuationDisplayDuration;
	const float revealDuration = shortWindow ? std::min(showDuration, duration * 0.25f) : showDuration;
	const float fadeDuration = shortWindow ? std::min(hideDuration, duration * 0.5f) : hideDuration;

	UpdateVisibility(onScreen, Game::Time::unscaledDeltaTime, revealDuration);

	if (onScreen && fadeDuration > 0.0f)
	{
		// 受付が終わるまでに消す
		const float progress = 1.0f - std::clamp(remaining / fadeDuration, 0.0f, 1.0f);
		const float amount = Easing::Evaluate(progress, Easing::Type::InOutSine);

		buttonWidget->Set_dissolveAmount(std::max(buttonWidget->Get_dissolveAmount(), amount));
	}
}

void CmdActionWidget::HideImmediately()
{
	showing = false;
	showTimer = 0.0f;
	dissolveTime = 0.0f;
	dissolveStart = 1.0f;

	if (!buttonWidget) return;

	buttonWidget->Set_dissolveAmount(1.0f);
	buttonWidget->Set_active(false);
}

void CmdActionWidget::SetExternalPrompt(float remaining, float duration)
{
	externalControl = true;
	externalRemaining = std::max(remaining, 0.0f);
	externalDuration = std::max(duration, externalRemaining);
	if (successEffect) successEffect->Set_useUnscaledTime(true);
}

void CmdActionWidget::PlaySuccess()
{
	externalSuccess = true;
	externalRemaining = 0.0f;
}

void CmdActionWidget::ResetPrompt()
{
	externalSuccess = false;
	externalRemaining = externalDuration = 0.0f;

	HideImmediately();
	if (successEffect) successEffect->Stop();
}

void CmdActionWidget::OnUpdate()
{
	const bool playerReady = player && player->Is_active() && !player->IsDead();
	const bool skillActive = !externalControl && playerReady && player->Is_justDodgeSkillActive();
	const bool skillStarted = skillActive && !wasSkillActive;
	wasSkillActive = skillActive;

	const bool continuationQueued = !externalControl && playerReady && player->IsJustDodgeSkillContinuationQueued();
	const bool continuationAccepted = continuationQueued && !wasContinuationQueued;
	wasContinuationQueued = continuationQueued;

	const bool onScreen = UpdateScreenPosition();
	if (onScreen) UpdatePulse();

	if (externalSuccess || skillStarted || continuationAccepted)
	{
		if (onScreen) successEffect->Play();
		HideImmediately();
	}
	else
	{
		float remaining = 0.0f;
		if (externalControl) remaining = externalRemaining;
		else if (playerReady)
			remaining = skillActive ? player->GetJustDodgeSkillInputRemaining() : player->GetJustDodgeInputRemaining();

		UpdatePrompt(onScreen, skillActive, remaining);
	}

	externalSuccess = false;
	WidgetGroup::OnUpdate();
}

void CmdActionWidget::OnDrawGUI()
{
	WidgetGroup::OnDrawGUI();

	if (externalControl) ImGui::SliderFloat2("画面位置（横・縦の比率）", &screenPositionRatio.x, 0.0f, 1.0f);

	ImGuiToolKit::DragDelayFloat("アニメーション時間", &animDuration, 0.01f, 0.01f, 10.0f);
	ImGuiToolKit::DragDelayFloat("表示のディゾルブ時間", &showDuration, 0.01f, 0.0f, 5.0f);
	ImGuiToolKit::DragDelayFloat("受付終了前のディゾルブ時間（ゲーム内秒）", &hideDuration, 0.01f, 0.0f, 5.0f);

	ImGui::Text("表示時間: %.2f", showTimer);
}
