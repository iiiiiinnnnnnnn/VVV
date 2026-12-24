#pragma once

#include "Core/Foundation/Property.h"

#include "LuaScript.h"
#include "Sight.h"
#include "Gameplay/Actor/Actor.h"
#include "Physics/Navigation/NavMeshAgent.h"

class Actor;
class NavMeshAgent;

class EnemyAI : public LuaScript
{
public:
	using Action = std::function<void()>;

	// LuaはResources/AIと拡張子を省略できる(省略時は後からLoad)
	EnemyAI(Object* owner, const std::string& path = {});

	void OnAwake() override;
	void OnStart() override;
	void OnEnabled() override;
	void OnDisabled() override;
	void OnUpdate() override;
	void OnLateUpdate() override;
	void OnRender(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_COG " 敵の行動制御"; }

	// カメラに映るまで開始を待つ
	void WaitForCamera(const Vector3& centerOffset, float radius);
	IS(waitingForCamera)

	// Luaとやり取りする値
	void AddAction(const std::string& name, Action enter = {}, Action update = {}, Action late = {}, Action exit = {});
	void SetBool(const std::string& name, bool value)
	{
		bools[name] = value;
	}
	void SetFloat(const std::string& name, float value)
	{
		floats[name] = value;
	}
	void SetVector3(const std::string& name, const Vector3& value)
	{
		vectors[name] = value;
	}
	bool GetBool(const std::string& name, bool fallback = false) const;
	float GetFloat(const std::string& name, float fallback = 0.0f) const;

	// ターゲット
	GETTER(target)
	void LockOn(Actor* actor);
	void SetSearchRange(float value);
	void Set_lostRange(float value);

	// 移動と向き
	void MoveToTarget(float speed);
	void StopMovement();
	void FaceTarget();
	void SetMovementLocked(bool value);
	void RefreshMovementSensors();

protected:
	void UpdateSensors() override;
	void BindEnvironment(sol::environment& environment) override;

private:
	float UpdateTarget(Actor* ownerActor, float searchRange, float lostRange);
	void UpdateTurnSensors(bool hasTarget);
	void UpdateSight();
	Sight::Settings GetSightSettings() const;
	bool IsVisibleToCamera() const;
	void DrawStateLabel(const RenderContext& rc) const;
	void DrawSightDebug() const;

	// Luaとやり取りする値
	std::unordered_map<std::string, bool> bools;
	std::unordered_map<std::string, float> floats;
	std::unordered_map<std::string, Vector3> vectors;
	std::unordered_map<std::string, std::vector<Action>> actions;
	std::string initialScriptPath;
	std::string stateName;

	// ターゲットと移動
	std::string targetTag = "Player";
	Actor* target = nullptr;
	Actor* lockedTarget = nullptr;
	NavMeshAgent* navMeshAgent = nullptr;
	float trackingTurnSpeed = 8.0f;
	bool movementLocked = false;

	// 前回の視界判定
	Sight::Result sight;

	// カメラ待機
	bool waitingForCamera = false;
	Vector3 cameraActivationCenter = Vector3::Zero;
	float cameraActivationRadius = 0.0f;

	// デバッグ表示
	static bool showSightDebug;
	static bool showStateLabel;
	Vector3 stateLabelOffset = {0.0f, 3.0f, 0.0f};

	// インスペクタ
	ImGui::bynder_view<bool> sightDebugView{this, "視界のデバッグ表示", showSightDebug, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<bool> stateLabelView{this, "頭上に状態名を表示", showStateLabel, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> labelHeightView{this, "状態名の表示高さ", stateLabelOffset.y, true, ImGui::FlagType::standard};
	ImGui::bynder_view<float> searchRangeView{this, "索敵距離", [this] { return GetFloat("SearchRange", 20.0f); },
		[this](float value) { SetSearchRange(value); }, true, ImGui::FlagType::standard, {.speed = 0.25f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> lostRangeView{this, "追跡解除距離", [this] { return GetFloat("LostRange"); },
		[this](float value) { Set_lostRange(value); }, true, ImGui::FlagType::standard, {.speed = 0.25f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> sightLengthView{this, "視線の長さ", [this] { return GetFloat("SightRayLength"); },
		[this](float value) { SetFloat("SightRayLength", value); }, true, ImGui::FlagType::standard, {.speed = 0.25f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> sightHeightView{this, "視線の開始高さ", [this] { return GetFloat("SightRayHeight"); },
		[this](float value) { SetFloat("SightRayHeight", value); }, true, ImGui::FlagType::standard, {.speed = 0.05f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_view<float> targetHeightView{this, "視線の対象高さ", [this] { return GetFloat("SightTargetHeight"); },
		[this](float value) { SetFloat("SightTargetHeight", value); }, true, ImGui::FlagType::standard, {.speed = 0.05f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_view<float> horizontalFovView{this, "水平視野角", [this] { return GetFloat("SightHorizontalFov"); },
		[this](float value) { SetFloat("SightHorizontalFov", value); }, true, ImGui::FlagType::degrees, {.speed = 0.5f, .min = 1.0f, .max = 179.0f}};
	ImGui::bynder_view<float> verticalFovView{this, "垂直視野角", [this] { return GetFloat("SightVerticalFov"); },
		[this](float value) { SetFloat("SightVerticalFov", value); }, true, ImGui::FlagType::degrees, {.speed = 0.5f, .min = 1.0f, .max = 179.0f}};
	ImGui::bynder_view<float> turnSpeedView{this, "追従時の旋回速度", trackingTurnSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 30.0f}};
	ImGui::bynder_view<float> turnThresholdView{this, "旋回開始角度", [this] { return GetFloat("TurnThreshold"); },
		[this](float value) { SetFloat("TurnThreshold", value); }, true, ImGui::FlagType::degrees, {.speed = 0.5f, .min = 0.0f, .max = 180.0f}};

	// 現在の状態
	ImGui::bynder_text waitingText{this, "カメラに映るまで待機", [this] { return waitingForCamera; }};
	ImGui::bynder_text stateText{this, "現在の状態", [this] { return stateName; }};
	ImGui::bynder_text targetText{this, "ターゲット", [this] { return target ? target->Get_name() : std::string("なし"); }};
	ImGui::bynder_text lockedTargetText{this, "固定ターゲット", [this] { return lockedTarget ? lockedTarget->Get_name() : std::string("なし"); }};
	ImGui::bynder_text distanceText{this, "ターゲットまでの距離", [this] { return std::format("{:.2f}", GetFloat("TargetDistance")); }};
	ImGui::bynder_text inSearchText{this, "索敵範囲内", [this] { return GetBool("IsTargetInSearchRange"); }};
	ImGui::bynder_text inLostText{this, "追跡範囲内", [this] { return GetBool("IsTargetInLostRange"); }};
	ImGui::bynder_text inSightText{this, "視野角内", [this] { return GetBool("IsTargetInSightAngle"); }};
	ImGui::bynder_text visibleText{this, "ターゲットを視認", [this] { return GetBool("IsTargetVisible"); }};
	ImGui::bynder_text destinationText{this, "移動先あり", [this] { return GetBool("HasDestination"); }};
	ImGui::bynder_text turningText{this, "旋回中", [this] { return GetBool("IsTurning"); }};
	ImGui::bynder_text turnAngleText{this, "旋回角度", [this] { return GetFloat("TurnAngle"); }, ImGui::FlagType::degrees};
	ImGui::bynder_text navMeshText{this, "ナビメッシュ", [this] { return navMeshAgent ? navMeshAgent->Get_statusMessage() : std::string("未取得"); }};
	ImGui::bynder_text speedText{this, "移動速度", [this] { return std::format("{:.2f}", navMeshAgent ? navMeshAgent->Get_currentSpeed() : 0.0f); }};

public:
	SETTER(targetTag)
	SETTER_VALUE(trackingTurnSpeed, std::max(value, 0.0f))
};
