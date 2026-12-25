#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class Animator;
class CharacterController;

class CharacterMotorComponent : public Component
{
public:
	void OnAwake() override;
	CharacterMotorComponent(Object* owner, Animator* animator, CharacterController* characterController);

	void OnUpdate() override;
	const char* GetDebugName() const override { return ICON_FA_COG " キャラクターモーター"; }
	int GetUpdateOrder() const override { return 150; }

	void SetRootMotionNode(const std::string& nodeName);
	void SetGroundSnapDistance(float upDistance, float downDistance);

	GETTER(rootMotionDelta)
	GETTER(lastMoveDelta)
	GETTER(verticalVelocity)
	IS(grounded)

private:
	bool RaycastGround(Vector3& position, Vector3& normal) const;
	void UpdateGravity();
	void SnapToGroundIfNeeded();

	Animator* animator = nullptr;
	CharacterController* characterController = nullptr;
	Vector3 externalVelocity = Vector3::Zero;
	Vector3 rootMotionDelta = Vector3::Zero;
	Vector3 lastMoveDelta = Vector3::Zero;
	float rootMotionScale = 1.0f;
	float gravity = -9.81f;
	float verticalVelocity = 0.0f;
	float groundSnapUpDistance = 0.2f;
	float groundSnapDownDistance = 0.5f;
	float groundSnapSpeed = 30.0f;
	float minimumGroundNormalY = 0.35f;
	bool useGravity = true;
	bool useRootMotion = true;
	bool useGroundSnap = true;
	bool grounded = false;

	// インスペクタ
	ImGui::bynder_view<bool> rootMotionView{this, "ルートモーションを使う", useRootMotion, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<bool> gravityUseView{this, "重力を使う", useGravity, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> gravityView{this, "重力", gravity, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -100.0f, .max = 100.0f}};
	ImGui::bynder_view<bool> groundSnapView{this, "地面への吸着を使う", useGroundSnap, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> snapUpView{this, "吸着する上方向の距離", groundSnapUpDistance, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 2.0f}};
	ImGui::bynder_view<float> snapDownView{this, "吸着する下方向の距離", groundSnapDownDistance, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 3.0f}};
	ImGui::bynder_view<float> snapSpeedView{this, "吸着の速さ", groundSnapSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_view<float> groundNormalView{this, "地面とみなす法線Yの下限", minimumGroundNormalY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f}};

public:
	SETTER(externalVelocity)
	SETTER(useRootMotion)
	SETTER(gravity)
	SETTER(useGravity)
	SETTER(useGroundSnap)
	SETTER_VALUE(rootMotionScale, (std::max)(value, 0.0f))

private:
	// 状態の表示
	ImGui::bynder_text rootDeltaText{this, "ルートモーションの移動量", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", rootMotionDelta.x, rootMotionDelta.y, rootMotionDelta.z); }};
	ImGui::bynder_text externalText{this, "外から加わる速度", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", externalVelocity.x, externalVelocity.y, externalVelocity.z); }};
	ImGui::bynder_text moveDeltaText{this, "移動量", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", lastMoveDelta.x, lastMoveDelta.y, lastMoveDelta.z); }};
	ImGui::bynder_text groundedText{this, "接地", [this] { return grounded; }};
	ImGui::bynder_text verticalText{this, "縦の速度", [this] { return std::format("{:.3f}", verticalVelocity); }};
};
