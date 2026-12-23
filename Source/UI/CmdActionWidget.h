#pragma once

#include "WidgetGroup.h"

class Player;
class Camera;
class DissolveWidget;
class EffectWidget;

class CmdActionWidget : public WidgetGroup
{
  public:
	enum class ActionBtns
	{
		A,
		B,
		X,
		Y
	};

	CmdActionWidget(const std::string& name, const std::string& maskPath, ActionBtns btn, Player* player,
		Camera* camera, const Vector2& defaultSize = {80, 80});

	void OnDrawGUI() override;

	void SetExternalPrompt(float remaining, float duration);
	void PlaySuccess();
	void ResetPrompt();

  protected:
	void OnAwake() override;
	void OnUpdate() override;

  private:
	bool UpdateScreenPosition();
	void UpdateVisibility(bool visible, float deltaTime, float revealDuration);
	void UpdatePulse();
	void UpdatePrompt(bool onScreen, bool skillActive, float remaining);
	void HideImmediately();

	ActionBtns button;
	std::string maskPath;
	Player* player = nullptr;
	Camera* camera = nullptr;
	Vector2 defaultSize = {80.0f, 80.0f};

	std::shared_ptr<DissolveWidget> buttonWidget;
	std::shared_ptr<EffectWidget> successEffect;

	bool externalControl = false;
	Vector2 screenPositionRatio = {0.5f, 0.7f};
	bool externalSuccess = false;
	float externalRemaining = 0.0f;
	float externalDuration = 0.0f;

	bool showing = false;
	bool wasSkillActive = false;
	bool wasContinuationQueued = false;
	float continuationDisplayDuration = 0.0f;

	float animDuration = 0.15f;
	float scaleTime = 0.0f;
	float showTimer = 0.0f;
	float showDuration = 0.15f;
	float hideDuration = 1.2f;
	float dissolveTime = 0.0f;
	float dissolveStart = 1.5f;
};
