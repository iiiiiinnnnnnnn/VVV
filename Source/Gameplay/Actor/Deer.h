#pragma once

#include "Core/Foundation/Property.h"

#include "Entity.h"
#include "Animation/Animator.h"
#include "Gameplay/AI/EnemyAI.h"
#include "Physics/Navigation/NavMeshAgent.h"

class VMDL;
class VMDLModel;
class Animator;
class CharacterController;
class EnemyAI;
class NavMeshAgent;
class HitstopVibrationComponent;

class Deer : public Entity
{
public:
	Deer(const Transform& transform, const std::string& modelPath = "Deer", bool inBossField = false);
	~Deer() override;

	void OnUpdate() override;
	void OnLateUpdate() override;
	void OnCollisionEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;
	void OnTriggerEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;
	void TakeDamage(const DamageData& damageData) override;

	void SetMonban(bool value)
	{
		monban = value;
		SetMaxLifeAndLife(Get_maxLife() * 3);
	}
	IS(monban)

private:
	void BreakCrystalOnContact(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal);
	void OnAwake() override;
	void ConfigureAI();

	enum class AnimationAction
	{
		Idle,
		Walking,
		Found,
		Preparing,
		Charging,
		Resting,
		Arrived,
		GettingUp
	};

	void BeginStationaryAction(AnimationAction action);
	void BeginWander();
	void UpdateWander();
	void BeginApproach();
	void UpdateApproach();
	void UpdateWalking(Actor* target = nullptr, bool faceOnly = false);
	void BeginAttackPreparation();
	void BeginCharge();
	void UpdateCharge();
	void StopCharge();
	void OnDamaged(const DamageData& damageData) override;
	void OnDead(const DamageData& damageData) override;

	std::string modelPath;
	VMDL* vmdl = nullptr;
	std::shared_ptr<VMDLModel> model;
	Animator* anim = nullptr;
	EnemyAI* controller = nullptr;
	NavMeshAgent* navMeshAgent = nullptr;
	CharacterController* cc = nullptr;
	HitstopVibrationComponent* hitstopVibration = nullptr;
	Vector3 chargeDirection = Vector3::Zero;
	Vector3 chargeTargetPosition = Vector3::Zero;
	float normalSlopeLimit = 70.0f;
	bool charging = false;
	bool deathCleanupPending = false;
	bool isFemare = false;
	bool monban = false;

	// インスペクタ
	ImGui::bynder_text aiText{this, "AI", [this] { return "Resources/AI/Deer.lua"; }};
	ImGui::bynder_text turnAngleText{this, "TurnAngle", [this] { return static_cast<float>(DEG(navMeshAgent->Get_currentTurnAngle())); }, ImGui::FlagType::degrees};
	ImGui::bynder_text targetTurnText{this, "TargetTurnAngle", [this] { return controller->GetFloat("TargetTurnAngle"); }, ImGui::FlagType::degrees};
	ImGui::bynder_text thresholdText{this, "TurnThreshold", [this] { return controller->GetFloat("TurnThreshold"); }, ImGui::FlagType::degrees};
	ImGui::bynder_text moveText{this, "MoveAmount", [this] { return std::format("{:.3f}", navMeshAgent->Get_currentSpeed()); }};
	ImGui::bynder_text turningText{this, "IsTurning", [this] { return controller->GetBool("IsTurning"); }};
	ImGui::bynder_text facingText{this, "IsFacingTarget", [this] { return controller->GetBool("IsFacingTarget"); }};
	ImGui::bynder_text chargeText{this, "CanCharge", [this] { return controller->GetBool("CanCharge"); }};
	ImGui::bynder_text statusText{this, "Status", [this] { return navMeshAgent->Get_statusMessage(); }};
	ImGui::bynder_text animationText{this, "Animation", [this] { return anim->GetCurrentStateName(); }};
};
