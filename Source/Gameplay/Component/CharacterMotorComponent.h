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
	ImGui::bynder_view<bool> rootMotionView{this, "Use Root Motion", useRootMotion, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<bool> gravityUseView{this, "Use Gravity", useGravity, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> gravityView{this, "Gravity", gravity, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -100.0f, .max = 100.0f}};
	ImGui::bynder_view<bool> groundSnapView{this, "Use Ground Snap", useGroundSnap, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> snapUpView{this, "Ground Snap Up", groundSnapUpDistance, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 2.0f}};
	ImGui::bynder_view<float> snapDownView{this, "Ground Snap Down", groundSnapDownDistance, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 3.0f}};
	ImGui::bynder_view<float> snapSpeedView{this, "Ground Snap Speed", groundSnapSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_view<float> groundNormalView{this, "Minimum Ground Normal Y", minimumGroundNormalY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f}};

public:
	SETTER(externalVelocity)
	SETTER(useRootMotion)
	SETTER(gravity)
	SETTER(useGravity)
	SETTER(useGroundSnap)
	SETTER_VALUE(rootMotionScale, (std::max)(value, 0.0f))

private:
	// 状態の表示
	ImGui::bynder_text rootDeltaText{this, "Root Motion Delta", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", rootMotionDelta.x, rootMotionDelta.y, rootMotionDelta.z); }};
	ImGui::bynder_text externalText{this, "External Velocity", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", externalVelocity.x, externalVelocity.y, externalVelocity.z); }};
	ImGui::bynder_text moveDeltaText{this, "Move Delta", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", lastMoveDelta.x, lastMoveDelta.y, lastMoveDelta.z); }};
	ImGui::bynder_text groundedText{this, "Grounded", [this] { return grounded; }};
	ImGui::bynder_text verticalText{this, "Vertical Velocity", [this] { return std::format("{:.3f}", verticalVelocity); }};
};
