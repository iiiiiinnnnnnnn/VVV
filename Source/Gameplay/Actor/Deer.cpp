#include "Core/Foundation/Random.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <ProfileKit/ProfileKit.h>
#include "Deer.h"

#include <cmath>
#include <algorithm>
#include "Animation/MultiLegFootIK.h"
#include "Gameplay/Component/ActorHitstopComponent.h"
#include "Gameplay/Scene/CameraEffectController.h"
#include "Physics/Core/PhysicsComponent.h"
#include "Physics/Navigation/NavMeshAgent.h"
#include "Audio/SoundSystem.h"
#include "Crystal.h"
#include "CrystalPart.h"
#include "Gameplay/AI/EnemyAI.h"
#include "Animation/LookAt.h"
#include "Physics/Collider/CharacterController.h"
#include "Animation/Animator.h"
#include "Rendering/Component/VMDL.h"
#include "Rendering/Component/HitstopVibrationComponent.h"
#include "Gameplay/Scene/TimeScaleController.h"

Deer::Deer(const Transform& transform, const std::string& modelPath, bool inBossField)
	: Entity(inBossField ? "BossFieldDeer" : "Deer", "Enemy", true, transform, 170.0f, 170.0f),
	  modelPath(modelPath)
{}

Deer::~Deer()
{
	Uninit();
}

void Deer::OnAwake()
{
	vmdl = AddComponent<VMDL>(modelPath);
	vmdl->Awake();
	anim = AddComponent<Animator>(vmdl->GetSharedModel());
	vmdl->BuildFootIK(anim);
	model = vmdl->GetSharedModel();
	vmdl->SetAutoUpdateTransform(false);

	// メス設定(1/3)
	isFemare = Random::Range(0, 2) == 0;
	if (isFemare) vmdl->ApplyMorph("HIDE_CRYSTAL");
	if (isFemare)
	{
		if (auto* sound = vmdl->GetSoundSource("DEAD"))
		{
			sound->pitchMax = 1.1f;
			sound->pitchMin = 1.2f;
		}
	}

	if (auto* footIK = vmdl->GetMultiLegFootIK())
	{
		footIK->SetContactOffset(-0.864f);
		footIK->SetModelVisualOffsetY(-0.22f);
	}
	anim->Load("Deer");
	const auto& nodes = model->GetNodes();
	const auto root = std::find_if(nodes.begin(), nodes.end(), [](const auto& node) {
		return node.name == "Armature" || node.name == "armature";
	});
	if (root != nodes.end()) anim->SetRootMotion(root->name, false);
	anim->SetIgnoreRootMotionY(true);

	// キャラクターコントローラー
	cc = AddComponent<CharacterController>(Layers::Get("Enemy"), 0.39f, 1.23f);
	cc->SetStepOffset(0.15f);
	cc->SetSlopeLimitDeg(70.0f);
	cc->SetContactOffset(0.1f);

	// HitstopVibrationComponent
	hitstopVibration = AddComponent<HitstopVibrationComponent>(model);
	AddComponent<ActorHitstopComponent>(model);

	// NavMeshAgent
	navMeshAgent = AddComponent<NavMeshAgent>();
	navMeshAgent->SetStoppingDistance(0.8f);
	navMeshAgent->SetTurnSpeed(1.0f);

	// LookAt
	auto lookAt = AddComponent<LookAt>(model.get(), "spine", "neck");
	lookAt->SetFilterTags({"Player"});

	// EnemyAI
	ConfigureAI();
}

void Deer::BeginStationaryAction(AnimationAction action)
{
	StopCharge();
	anim->SetInt("action", static_cast<int>(action));
	controller->SetBool("AnimationFinished", false);
}

void Deer::ConfigureAI()
{
	controller = AddComponent<EnemyAI>("Deer.lua");
	float idleCycleDuration = 0.0f;
	for (const auto& state : anim->GetLayer(0).states)
		if (state.name == "idle" || state.name == "idleRepeat" || state.name == "idleLook")
			idleCycleDuration += anim->GetStateLength(state);
	controller->SetFloat("IdleCycleDuration", idleCycleDuration);

	if (auto* ik = vmdl->GetMultiLegFootIK())
	{
		ik->SetModelVisualOffsetY(-0.07f);
		ik->SetContactOffset(-0.044f);
	}

	// LuaのAction内で一度だけ進め、移動結果をそのフレームの判断とアニメーションへ渡す。
	navMeshAgent->SetManualUpdate(true);
	navMeshAgent->SetStayOnNavMesh(true);

	controller->AddAction("Wait", [this] { BeginStationaryAction(AnimationAction::Idle); });
	controller->AddAction("Found", [this] { BeginStationaryAction(AnimationAction::Found); });
	controller->AddAction("Rest", [this] { BeginStationaryAction(AnimationAction::Resting); });
	controller->AddAction("GetUp", [this] { BeginStationaryAction(AnimationAction::GettingUp); });
	controller->AddAction("Arrived", [this] { BeginStationaryAction(AnimationAction::Arrived); });
	controller->AddAction("Wander",
		std::bind(&Deer::BeginWander, this),
		std::bind(&Deer::UpdateWander, this), {},
		std::bind(&Deer::StopCharge, this));
	controller->AddAction("Approach",
		std::bind(&Deer::BeginApproach, this),
		std::bind(&Deer::UpdateApproach, this), {},
		std::bind(&Deer::StopCharge, this));
	controller->AddAction("Attack_Prepare",
		std::bind(&Deer::BeginAttackPreparation, this),
		{}, {},
		std::bind(&Deer::StopCharge, this));
	controller->AddAction("Chase",
		std::bind(&Deer::BeginCharge, this),
		std::bind(&Deer::UpdateCharge, this), {},
		std::bind(&Deer::StopCharge, this));
	controller->AddAction("Recovery", [this] { BeginStationaryAction(AnimationAction::Idle); });

	anim->AddCallbackFunc("ActionFinished", [this](const Animator::State& state) {
		const auto action = static_cast<AnimationAction>(anim->GetInt("action"));
		const bool finished =
			(action == AnimationAction::Found && state.name == "found") ||
			(action == AnimationAction::Arrived && state.name == "arrived") ||
			(action == AnimationAction::Resting && (state.name == "rest" || state.name == "seated")) ||
			(action == AnimationAction::GettingUp && state.name == "getUp") ||
			(action == AnimationAction::Preparing && (state.name == "readyL" || state.name == "readyR"));
		if (finished) controller->SetBool("AnimationFinished", true);
	}, {});
	anim->BindCallbacks();
}

void Deer::BeginWander()
{
	StopCharge();
	anim->SetInt("action", static_cast<int>(AnimationAction::Walking));
	navMeshAgent->SetSpeed(controller->GetFloat("FreedomMoveSpeed", 1.0f));
	navMeshAgent->MoveToRandomPosition(
		controller->GetFloat("FreedomMinDistance", 3.0f),
		controller->GetFloat("FreedomMaxDistance", 10.0f));
	controller->RefreshMovementSensors();
}

void Deer::UpdateWander()
{
	UpdateWalking();
}

void Deer::BeginApproach()
{
	StopCharge();
	anim->SetInt("action", static_cast<int>(AnimationAction::Walking));
	navMeshAgent->SetSpeed(controller->GetFloat("ApproachMoveSpeed", 2.0f));
}

void Deer::UpdateApproach()
{
	Actor* target = controller->GetTarget();
	if (!target)
	{
		StopCharge();
		return;
	}

	const bool canCharge = !cc->IsPathBlocked(target->transform.position, target);
	controller->SetBool("CanCharge", canCharge);
	UpdateWalking(target, canCharge);
}

void Deer::UpdateWalking(Actor* target, bool faceOnly)
{
	navMeshAgent->SetTurnThresholdDegrees(controller->GetFloat("TurnThreshold"));
	navMeshAgent->SetAngularSpeed(controller->GetFloat("TurnAngularSpeed"));

	if (faceOnly)
	{
		navMeshAgent->Stop();
		navMeshAgent->FacePosition(target->transform.position);
	}
	else if (target)
	{
		navMeshAgent->MoveToTarget(target);
	}
	else
	{
		navMeshAgent->UpdateMovement();
	}

	const bool turning = navMeshAgent->IsTurning();
	const float angle = navMeshAgent->GetTurnAngle();
	anim->SetBool("turnR", turning && angle > 0.0f);
	anim->SetBool("turnL", turning && angle < 0.0f);
	anim->SetFloat("speed", navMeshAgent->GetMoveAmount());
	controller->RefreshMovementSensors();
}

void Deer::BeginAttackPreparation()
{
	StopCharge();
	chargeDirection = transform.GetForward();
	chargeDirection.y = 0.0f;
	if (chargeDirection.LengthSquared() <= eps) chargeDirection = Vector3::UnitZ;
	chargeDirection.Normalize();
	float distance = controller->GetFloat("AttackOverDistance", 20.0f);
	if (Actor* target = controller->GetTarget())
	{
		Vector3 toTarget = target->transform.position - transform.position;
		toTarget.y = 0.0f;
		distance = toTarget.Length();
	}
	chargeTargetPosition = transform.position + chargeDirection * distance;
	anim->SetInt("preparation", Random::Range(0, 1));
	anim->SetInt("action", static_cast<int>(AnimationAction::Preparing));
	controller->SetBool("AnimationFinished", false);
}

void Deer::BeginCharge()
{
	normalSlopeLimit = cc->GetSlopeLimitDeg();
	cc->SetSlopeLimitDeg(45.0f);
	charging = true;
	anim->SetInt("action", static_cast<int>(AnimationAction::Charging));

	const float overDistance = controller->GetFloat("AttackOverDistance", 16.0f);
	const float moveSpeed = controller->GetFloat("AttackMoveSpeed", 6.0f);
	const Vector3 chargeOffset = chargeDirection * overDistance;
	const Vector3 destination = chargeTargetPosition + chargeOffset;

	navMeshAgent->SetSpeed(moveSpeed);
	navMeshAgent->SetChargeMovement(true);
	navMeshAgent->MoveToPosition(destination);
}

void Deer::UpdateCharge()
{
	if (charging) navMeshAgent->UpdateMovement();
	anim->SetFloat("speed", navMeshAgent->GetMoveAmount());
	controller->RefreshMovementSensors();

	Actor* target = controller->GetTarget();
	if (!charging || !navMeshAgent->HasDestination())
	{
		StopCharge();
		return;
	}

	// 突進方向に対して、プレイヤーが後方へ抜けたら空振りとして終了する。
	Vector3 toTarget = (target ? target->transform.position : chargeTargetPosition) - transform.position;
	toTarget.y = 0.0f;
	if (chargeDirection.Dot(toTarget) < 0.0f) StopCharge();
}

void Deer::StopCharge()
{
	if (charging) cc->SetSlopeLimitDeg(normalSlopeLimit);
	charging = false;
	navMeshAgent->SetChargeMovement(false);
	controller->StopMovement();
	controller->SetBool("CanCharge", false);
	controller->RefreshMovementSensors();
	anim->SetFloat("speed", 0.0f);
	anim->SetBool("turnR", false);
	anim->SetBool("turnL", false);
}

void Deer::OnUpdate()
{
	PROFILE_FUNCTION();
	if (deathCleanupPending)
	{
		if (GetComponent<ActorHitstopComponent>()->IsStopping()) return;
		if (anim->GetCurrentStateName() != "dead" || !anim->GetNextStateName().empty() ||
			anim->GetCurrentAnimationRemainingTime() > eps) return;
		vmdl->GetRenderer()->PlayParticleEmitter("DEAD", true);
		vmdl->GetRenderer()->PlayParticleEmitter("DEAD2", true);
		// deer消える直前にクリスタル
		CrystalPart::Spawn(transform.position + Vector3(0.0f, 2.0f, 0.0f),
			{0.0f, 3.0f, 0.0f}, 3, 0.4f, 4.0f, 0.5f, this);
		Destroy();
		return;
	}

	Entity::OnUpdate();

	anim->SetBool("dead", IsDead());
}

void Deer::OnLateUpdate()
{
	PROFILE_FUNCTION();
	vmdl->UpdateTransform(transform.GetMatrix());

	if (cc)
	{
		cc->ClearDebugRenderPosition();
	}
}

void Deer::OnDrawGUI()
{
	ImGui::TextUnformatted("AI：Resources/AI/Deer.lua");

	ImGui::Separator();

	ImGui::Text("TurnAngle: %.3f", DEG(navMeshAgent->GetTurnAngle()));
	ImGui::Text("TargetTurnAngle: %.3f", controller->GetFloat("TargetTurnAngle"));
	ImGui::Text("TurnThreshold: %.3f", controller->GetFloat("TurnThreshold"));
	ImGui::Text("MoveAmount: %.3f", navMeshAgent->GetMoveAmount());

	ImGui::Text("IsTurning: %d", controller->GetBool("IsTurning"));
	ImGui::Text("IsFacingTarget: %d", controller->GetBool("IsFacingTarget"));
	ImGui::Text("CanCharge: %d", controller->GetBool("CanCharge"));

	ImGui::Text("Status: %s", navMeshAgent->GetStatusMessage().c_str());
	ImGui::Text("Animation: %s", anim->GetCurrentStateName().c_str());

	Entity::OnDrawGUI();
}

void Deer::OnCollisionEnter(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	if (IsDead() || deathCleanupPending) return;
	if (!PhysicsComponent::IsLive(self) || !PhysicsComponent::IsLive(other)) return;
	if (!self->IsActive() || !other->IsActive()) return;

	BreakCrystalOnContact(self, other, point, normal);
}

void Deer::BreakCrystalOnContact(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	if (!charging) return;

	auto* crystal = dynamic_cast<Crystal*>(other->GetOwner());
	if (!crystal || crystal->IsDead()) return;

	crystal->TakeDamage({
		.damage = crystal->GetLife(),
		.isForceDamage = true,
		.attackerCollider = self,
		.targetCollider = other,
		.hitPosition = point,
		.hitNormal = normal,
	});
}

void Deer::OnTriggerEnter(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	if (IsDead() || deathCleanupPending) return;
	if (!PhysicsComponent::IsLive(self) || !PhysicsComponent::IsLive(other)) return;
	if (!self->IsActive() || !other->IsActive()) return;

	// クリスタルが当たってきた
	BreakCrystalOnContact(self, other, point, normal);

	// 自分がEnemyAtkじゃない場合　無視
	if (self->GetLayerId() != Layers::Get("EnemyAtk")) return;

	// プレイヤーが当たってきた
	if (other->GetLayerId() == Layers::Get("Player"))
	{
		Entity* player = dynamic_cast<Entity*>(other->GetOwner());
		if (!player || !player->CompareTag("Player")) return;

		StopCharge();

		DamageData damageData{
			.damage = 10.0f,
			.knockBackPower = 7.0f,
			.attackerCollider = self,
			.targetCollider = other,
			.hitPosition = point,
			.hitNormal = normal,
		};
		player->TakeDamage(damageData);
	}
}

void Deer::TakeDamage(const DamageData& damageData)
{
	DamageData newDamageData = damageData;

	// 門番deerは通常攻撃じゃほぼ倒せない
	if (monban)
	{
		if (!newDamageData.specialAttack && !newDamageData.isForceDamage)
		{
			newDamageData.damage *= 0.1f;
		}
	}

	Entity::TakeDamage(newDamageData);
}

void Deer::OnDamaged(const DamageData& damageData)
{
	if (damageData.attackerCollider && damageData.attackerCollider->GetLayerId() == Layers::Get("PlayerAtk"))
	{
		// プレイヤーからの攻撃だけhitstopとか再生
		GetComponent<ActorHitstopComponent>()->Request(0.15f);
		CameraEffectController::Request(0.2f, 0.1f);
		hitstopVibration->HitStop(0.12f, 0.1f);
	}

	StopCharge();
	if (damageData.attackerCollider)
	{
		Actor* attacker = dynamic_cast<Actor*>(damageData.attackerCollider->GetOwner());
		if (attacker) controller->LockOn(attacker);
	}

	// ダメージサウンド
	vmdl->GetRenderer()->PlaySoundSource("DAMAGED");
}

void Deer::OnDead(const DamageData& damageData)
{
	if (deathCleanupPending) return;
	StopCharge();
	navMeshAgent->SetActive(false);
	controller->SetActive(false);

	for (PhysicsComponent* collider : GetComponents<PhysicsComponent>())
	{
		if (collider) collider->SetActive(false);
	}
	if (cc) cc->ReleaseController();

	vmdl->GetRenderer()->PlaySoundSource("DEAD");

	anim->SetBool("dead", true);
	if (auto* footIK = vmdl->GetMultiLegFootIK()) footIK->SetActive(false);
	deathCleanupPending = true;
}
