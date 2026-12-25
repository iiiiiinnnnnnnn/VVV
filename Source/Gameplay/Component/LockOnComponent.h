#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Core/Object/Component.h"
#include "Gameplay/Actor/Actor.h"

class Actor;
class Entity;

class LockOnComponent : public Component
{
public:
	void OnAwake() override;
	LockOnComponent(Object* owner);

	void OnUpdate() override;
	void OnDisabled() override;
	void OnDrawGUI() override;
	const char* GetDebugName() const override { return ICON_FA_BULLSEYE " ロックオン"; }

	void LockOn(Actor* actor);
	bool LockOnNearestEnemy();
	void ClearTarget();
	void PauseRotation(float duration);
	void ReleaseIfMovingAway(const Vector3& worldMoveDirection);

	Actor* Get_target() const
	{
		return IsTargetValid() ? target : nullptr;
	}
	bool IsLockedOn() const
	{
		return Get_target();
	}

private:
	int GetUpdateOrder() const override
	{
		return 200;
	}
	Actor* GetAttackCandidate() const;
	bool IsTargetValid() const;

	Entity* ownerEntity = nullptr;
	Actor* target = nullptr;
	std::weak_ptr<Actor> targetLifetime;
	float acquireRange = 10.0f;
	float lostRange = 30.0f;
	float rotationSpeed = 8.0f;
	float releaseMoveDot = -0.25f;
	Countdown rotationPauseTimer{ 0.0f };
	bool aimActive = false;
	bool rotationPaused = false;

	// インスペクタ
	ImGui::bynder_view<float> acquireRangeView{this, "捕捉する距離", acquireRange, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> lostRangeView{this, "外れる距離", lostRange, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> rotationSpeedView{this, "回転の速さ", rotationSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 30.0f}};
	ImGui::bynder_button clearButton{this, "ターゲットを解除", [this] { ClearTarget(); }};

public:
	SETTER(aimActive)
	SETTER(rotationPaused)
	SETTER_VALUE(lostRange, std::max(value, 0.0f))
	SETTER_VALUE(acquireRange, std::max(value, 0.0f))
	SETTER_VALUE(rotationSpeed, std::max(value, 0.0f))

private:
	// 状態の表示
	ImGui::bynder_text targetText{this, "ターゲット", [this] { return IsTargetValid() ? target->Get_name() : std::string("None"); }};
	ImGui::bynder_text aimText{this, "狙い中", [this] { return aimActive; }};
	ImGui::bynder_text pausedText{this, "回転停止中", [this] { return rotationPaused; }};
	ImGui::bynder_text pauseTimeText{this, "回転を止める残り時間", [this] { return static_cast<float>(rotationPauseTimer.Get_remaining()); }, ImGui::FlagType::seconds};
};
