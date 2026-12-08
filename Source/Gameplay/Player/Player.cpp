#include "Core/Foundation/StrUtils.h"
#include "Core/Foundation/Random.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <ProfileKit/ProfileKit.h>
#include "Player.h"
#include "PlayerInput.h"
#include <InputKit/InputKit.h>
#include "Gameplay/Camera/ThirdPersonCameraController.h"
#include "Gameplay/Scene/SceneManager.h"
#include "Gameplay/Scene/TestPlayScene.h"
#include "Rendering/Component/Terrain.h"
#include "Gameplay/Stage/Component/StageLoader.h"
#include "Application/Time/GameTime.h"
#include "Rendering/Core/Graphics.h"
#include "Gameplay/Scene/PostProcessController.h"
#include "Gameplay/Scene/CameraEffectController.h"
#include "Gameplay/Scene/TimeScaleController.h"
#include "Gameplay/Actor/ActorManager.h"
#include "Gameplay/Actor/Deer.h"
#include "Gameplay/Actor/Aracore.h"
#include "Gameplay/Component/CharacterMotorComponent.h"
#include "Gameplay/Component/LockOnComponent.h"
#include "Physics/Core/PhysicsManager.h"
#include "Physics/Collider/VMDLColliderComponent.h"
#include "Rendering/Component/VMDLModelComponent.h"
#include "Rendering/Component/AfterimageComponent.h"
#include "Rendering/Effect/Effect.h"
#include "Rendering/Effect/EffectManager.h"
#include "Audio/SoundSystem.h"
#include <sol/sol.hpp>
#include <cassert>
#include <cmath>
#include "Application/Tools/GamePadVib.h"

// 生成と初期設定

Player::Player() : Entity("Player", "Player", true, Transform(), 200.0f, 200.0f) {}

void Player::OnAwake()
{
	InitializeModel();
	InitializeMovement();
	RegisterAnimationCallbacks();

	// SetFootPositionとSetPositionは両方呼ばない
	cc->SetFootPosition({36.82f, 0.4f, 5.148f});

	// 注視処理
	auto lookAt = AddComponent<LookAt>(
		model.get(), "head", "neck_01");
	lookAt->SetFilterTags({"Enemy"});

	// プレイヤーはダメージのクールダウン長い
	GetCooldowns().DamageCooldownDuration = 1.5f;

	// 回避の残像には描画リソースと取得時の姿勢だけを保持する
	afterimage = AddComponent<AfterimageComponent>(model);

	attackHitEffect = EffectManager::Instance().LoadEffect("critical");
	attackHitEffect->SetBillboard(true);

	hpGaugeNodeIndex = model->GetNodeIndex("spine_02");
}

Vector3 Player::GetHPGaugePosition() const
{
	if (!model || hpGaugeNodeIndex < 0 || hpGaugeNodeIndex >= static_cast<int>(model->GetNodes().size()))
		return transform.position;
	// 描画メッシュと同じ骨のワールド行列・モデル倍率を使う
	return model->GetScaledAttachmentTransform(model->GetNodes()[hpGaugeNodeIndex].worldTransform).Translation();
}

Player::~Player()
{
	Uninit();
}

void Player::OnUninit()
{
	// エフェクトの描画登録は、退場した時点で解除する。
	attackHitEffect.reset();
}

void Player::InitializeModel()
{
	// VMDL読み込み
	vmdl = AddComponent<VMDL>("Player/CombatGirls_Sword_Shield");
	vmdl->Awake();
	model = vmdl->GetSharedModel();
	vmdl->SetAutoUpdateTransform(false);
	vmdl->SetModelYawOffset(RAD(180.0f)); // 反転
	RemapQuickshiftWindTracks(*model);

	// 足音切り替え用
	footSound = vmdl->GetSoundSource("FOOTSTEP");

	// 状態遷移とゲーム固有コールバックはAnimator側で設定する
	anim = AddComponent<Animator>(model);
	vmdl->BuildFootIK(anim);
	anim->Load("Player");
}

void Player::InitializeMovement()
{
	// キャラクターコントローラ生成
	constexpr float radius = 0.25f;
	constexpr float totalHeight = 1.7f;
	constexpr float capsuleHeight = totalHeight - radius * 2.0f;

	cc = AddComponent<CharacterController>(Layers::Get("Player"), radius, capsuleHeight);
	cc->SetStepOffset(0.15f);
	cc->SetSlopeLimitDeg(70.0f);
	cc->SetContactOffset(0.05f);
	cc->SetOwnerAnchorAtCenter(false);
	cc->SetOwnerAnchorOffsetY(0.0f);
	cc->SetConstrainedClimbing(true);

	motor = AddComponent<CharacterMotorComponent>(anim, cc);
	motor->SetRootMotionNode("root");

	lockOnComponent = AddComponent<LockOnComponent>();
	lockOnComponent->SetAcquireRange(10.0f);
	lockOnComponent->SetLostRange(20.0f);
	lockOnComponent->SetRotationSpeed(6.0f);
}

void Player::RemapQuickshiftWindTracks(VMDLModel& model)
{
	auto& particleData = model.GetVmdlParticleData();

	const auto findEmitter = [&particleData](const char* name) {
		for (int i = 0; i < static_cast<int>(particleData.emitters.size()); ++i)
			if (EqualsIgnoreCase(particleData.emitters[i].name, name)) return i;
		return -1;
	};
	const int front = findEmitter("WIND_F");
	const int back = findEmitter("WIND_B");
	const int left = findEmitter("WIND_L");
	const int right = findEmitter("WIND_R");
	if (front < 0 || back < 0 || left < 0 || right < 0) return;

	for (auto& track : particleData.tracks)
	{
		if (track.animationName == "SS_Quickshift_F") track.emitterIndex = back;
		else if (track.animationName == "SS_Quickshift_B") track.emitterIndex = front;
		else if (track.animationName == "SS_Quickshift_L") track.emitterIndex = right;
		else if (track.animationName == "SS_Quickshift_R") track.emitterIndex = left;
	}
}

void Player::RegisterAnimationCallbacks()
{
	// 遷移先の開始時に両方のフラグを更新し、攻撃中断や連続攻撃にも対応する。
	anim->AddCallbackFunc("LockOnAttack", [this](const Animator::State&) {
		if (!justDodgeSkillActive) lockOnComponent->LockOnNearestEnemy();
		lockOnComponent->SetAimActive(true);
		lockOnComponent->SetRotationPaused(justDodgeSkillActive);
	}, {});
	anim->AddCallbackFunc("LockOnHit", [this](const Animator::State&) {
		lockOnComponent->SetAimActive(false);
		lockOnComponent->SetRotationPaused(true);
	}, {});
	anim->AddCallbackFunc("LockOnIdle", [this](const Animator::State&) {
		lockOnComponent->SetAimActive(false);
		lockOnComponent->SetRotationPaused(justDodgeSkillActive);
	}, {});
	anim->AddCallbackFunc("DodgeStart", [this](const Animator::State&) {
		savedInputDodgeTimer.Stop();
		dodgeCooldownTimer.Reset(dodgeCooldownDuration);
		dodgeInvincible = false;
		justDodgeWindowActive = false;
		justDodgeTriggered = false;
		justDodgeAttacker = nullptr;
		justDodgeSkillActive = false;
		crouching = false;
		sprinting = false;
		anim->SetFloat("Speed", 0.0f);
		anim->SetBool("IsSprinting", false);
		anim->SetBool("IsCrouching", false);
	}, {});
	anim->AddCallbackFunc("JustDodgeRetreatStart", [this](const Animator::State&) {
		Actor* target = GetJustDodgeTarget();
		if (!target) return;
		Vector3 direction = target->transform.position - transform.position;
		direction.y = 0.0f;
		if (direction.LengthSquared() > eps * eps)
			transform.SetRotation(Quaternion::CreateFromYawPitchRoll(atan2f(direction.x, direction.z), 0.0f, 0.0f));
		if (cameraController) cameraController->RequestAlignToPlayerForward();
		justDodgeTriggered = false;
		justDodgeSkillTarget = target->weak_from_this();
		justDodgeSkillActive = true;
		savedInputAttackTimer.Stop();
		savedInputDodgeTimer.Stop();
		dodgeInvincible = true;
		crouching = false;
		sprinting = false;
		dodgeCooldownTimer.Reset(dodgeCooldownDuration);
		lockOnComponent->LockOn(target);
		lockOnComponent->SetRotationPaused(true);
		anim->SetFloat("Speed", 0.0f);
		anim->SetBool("IsSprinting", false);
		anim->SetBool("IsCrouching", false);
	}, {});
	anim->AddCallbackFunc("DodgeInvincible", [this](const Animator::State&) {
		justDodgeWindowActive = true;
		dodgeInvincible = true;
	}, [this](const Animator::State&) {
		justDodgeWindowActive = false;
		dodgeInvincible = justDodgeSkillActive;
	});
	anim->AddCallbackFunc("JustDodgeSkillStart", [this](const Animator::State&) {
		ActivateJustDodgeSkill();
	}, {});
	anim->AddCallbackFunc("SkillContinueState", {}, {});
	anim->AddCallbackFunc("SkillContinueWindow", {}, {});
	anim->AddCallbackFunc("SkillContinueStart", [this](const Animator::State&) {
		Actor* target = lockOnComponent ? lockOnComponent->GetTarget() : nullptr;
		if (!target || !target->CompareTag("Enemy")) return;
		justDodgeSkillTarget = target->weak_from_this();
		Vector3 direction = target->transform.position - transform.position;
		direction.y = 0.0f;
		if (direction.LengthSquared() > eps * eps)
			transform.SetRotation(Quaternion::CreateFromYawPitchRoll(atan2f(direction.x, direction.z), 0.0f, 0.0f));
	}, {});
	anim->AddCallbackFunc("MovementInput", {}, {}, [this](const Animator::State&) {
		UpdateInput(InputMode::Movement);
	});
	anim->AddCallbackFunc("ActionInput", {}, {}, [this](const Animator::State&) {
		UpdateInput(InputMode::Action);
	});
	anim->AddCallbackFunc("DodgeInput", {}, {}, [this](const Animator::State&) {
		UpdateInput(InputMode::Dodge);
	});
	anim->AddCallbackFunc("SkillInput", {}, {}, [this](const Animator::State&) {
		UpdateInput(InputMode::Skill);
	});
	anim->BindCallbacks();
}

void Player::DeathOfFall()
{
	// 万が一奈落に落ちたらプレイヤーは落下死せずに上にTP。ついでに回復してあげる
	cc->SetPosition(transform.position.x, 10.0f, transform.position.z);
	Heal(maxLife - life);
}

void Player::SetSpawnTransform(const Transform& spawnTransform)
{
	transform.position = spawnTransform.position;
	transform.rotation = spawnTransform.rotation;
	if (cc) cc->SetFootPosition(spawnTransform.position);
}

// 毎フレームの更新

void Player::OnUpdate()
{
	PROFILE_FUNCTION();
	START_PROFILER("Player::OnUpdate");
	Entity::OnUpdate();
	savedInputAttackTimer.Update(Game::Time::unscaledDeltaTime);
	UpdateAttackContacts();
	UpdateWaterDamage();
	UpdateFootSound();
	UpdateBattleStatus();
	UpdateHealth();
	if (dodgeInvincible)
		PostProcessController::Instance().RequestInvincibilityAura();
	if (motor)
	{
		motor->SetExternalVelocity(knockBackVelocity);
	}

	UpdateTerrainDeformInput();
	END_PROFILER();
}

void Player::OnLateUpdate()
{
	PROFILE_FUNCTION();
	START_PROFILER("Player::OnLateUpdate");
	vmdl->UpdateTransform(transform.GetMatrix());

	if (cc)
	{
		cc->ClearDebugRenderPosition();
	}
	END_PROFILER();
}

void Player::OnDrawGUI()
{
	Entity::OnDrawGUI();

	ImGui::Text("回避無敵時間: %s", dodgeInvincible ? "Yes" : "No");
	ImGui::Text("ジャスト回避: %s", justDodgeTriggered ? "Yes" : "No");
	ImGui::Text("回避待機時間: %.2f", dodgeCooldownTimer.GetRemaining());
	ImGui::Text("ジャスト回避入力残り時間: %.2f", GetJustDodgeInputRemaining());
	ImGui::Text("ジャスト回避スキル入力残り時間: %.2f", GetJustDodgeSkillInputRemaining());
	ImGui::Text("ジャスト回避スキル継続可能: %s", CanContinueJustDodgeSkill() ? "Yes" : "No");
	ImGui::Text("ジャスト回避スキル継続入力待機: %s", IsJustDodgeSkillContinuationQueued() ? "Yes" : "No");
	ImGui::Text("ジャスト回避スキル使用中: %s", IsUsingJustDodgeSkill() ? "Yes" : "No");
	ImGui::Text("しゃがみ中: %s", crouching ? "Yes" : "No");
	ImGui::Text("走り中: %s", sprinting ? "Yes" : "No");
	ImGui::Text("水中: %s", isInWater ? "Yes" : "No");
	ImGui::Text("死亡シーケンス中: %s", deathSequenceActive ? "Yes" : "No");
	ImGui::Text("死亡シーケンス残り時間: %.2f", deathSequenceTimer.GetRemaining());
}

void Player::UpdateAttackContacts()
{
	for (auto& [attack, targets] : attackContacts)
	{
		for (auto& [actor, contact] : targets)
			std::erase_if(contact.colliders, [](PhysicsComponent* collider) {
				return !PhysicsComponent::IsLive(collider) || !collider->IsActive();
			});
		std::erase_if(targets, [](const auto& target) {
			return target.second.target.expired() || target.second.colliders.empty();
		});
	}
	std::erase_if(attackContacts, [](const auto& attack) {
		return !PhysicsComponent::IsLive(attack.first) || !attack.first->IsActive() || attack.second.empty();
	});
}

void Player::UpdateTerrainDeformInput()
{
	const bool deformKeyHeld =
		InputKit::InputSystem::IsFocusedWindow() && (GetAsyncKeyState('U') & 0x8000) != 0;
	if (deformKeyHeld && !terrainDeformKeyHeld)
	{
		Scene* scene = SceneManager::Instance().GetCurrentScene();
		Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
		Terrain* terrain = stage ? stage->GetComponent<Terrain>() : nullptr;
		if (terrain) terrain->Deform(transform.position, Vector3::Down, 5.0f);
	}
	terrainDeformKeyHeld = deformKeyHeld;
}

void Player::UpdateFootSound()
{
	if (!footSound) return;

	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	Terrain* terrain = stage ? stage->GetComponent<Terrain>() : nullptr;
	if (!terrain) return;

	const std::string layerName = terrain->GetSurfaceLayerName(transform.position);
	if (isInWater)
	{
		footSound->soundPath = "SE/Player/pl_water";
	}
	else if (layerName == "grass")
	{
		footSound->soundPath = "SE/Player/pl_walk_grass";
	}
	else if (layerName == "rock" || layerName == "stone" || layerName == "dirt")
	{
		footSound->soundPath = "SE/Player/pl_walk_rock";
	}
	else
	{
		footSound->soundPath = "";
	}
}

void Player::UpdateBattleStatus()
{
	inBattleTimer.Update(Game::Time::deltaTime);
}

void Player::UpdateWaterDamage()
{
	// Sceneから水位持ってくるのめっちゃめんどいですが、とりあえずこのままでいきます。
	// 何か問題あれば直す
	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	StageLoader* stageLoader = stage ? stage->GetComponent<StageLoader>() : nullptr;
	// 水ある＝水-0.4でダメージ、ない＝-0.3でダメージ
	float waterDamageHeight = stageLoader ? stageLoader->GetWorldWaterHeight() - 0.4f : -0.3f;
	isInWater = transform.position.y < waterDamageHeight;

	// vignette : 毒沼
	PostProcessController::Instance().SetPoisonVignette(!deathSequenceActive && isInWater);

	if (deathSequenceActive)
	{
		UpdateDeathSequence();
		if (motor) motor->SetExternalVelocity(knockBackVelocity);
		return;
	}
	dodgeCooldownTimer.Update(Game::Time::unscaledDeltaTime);

	// 水中にいる間、一定間隔でダメージを与える。
	if (isInWater)
	{
		if (damageLowerHeightTimer.GetElapsed() > damageLowerHeightTimer.GetDuration())
		{
			DamageData dmgData;
			dmgData.damage = damageWaterAmount;
			dmgData.hitPosition.reset();
			dmgData.targetCollider = nullptr;

			TakeDamage(dmgData);

			vmdl->GetRenderer()->PlaySoundSource("WATER_DAMAGE");

			damageLowerHeightTimer.Reset();
		}
		damageLowerHeightTimer.Advance();
	}
	else
	{
		damageLowerHeightTimer.Reset();
	}
}

void Player::UpdateInput(InputMode mode)
{
	UpdateDodgeState(mode);
	auto* playerInput = GetPlayerInput();
	const InputContext input = playerInput && playerInput->IsActive() && !IsDead()
		? playerInput->Poll() : InputContext{};
	const float inputLength = sqrtf(input.moveX * input.moveX + input.moveZ * input.moveZ);
	const Vector3 dodgeDirection = GetDodgeInputDirection(input);

	if (input.Held(PlayerAction::AlignCamera) && cameraController)
		cameraController->RequestAlignToPlayerForward();

	// 回避方向は移動による旋回より先に確定する。
	UpdateDodgeInputBuffer(dodgeDirection);
	UpdateLocomotionInput(input, inputLength, mode, dodgeDirection.LengthSquared() > eps * eps);
	HandleAttackInput(input);
	if (savedInputDodgeTimer.GetRemaining() > 0.0f) QuickShift(savedInputDodge);
}

Vector3 Player::GetDodgeInputDirection(const InputContext& input) const
{
	if (input.Down(PlayerAction::QuickDefaultForward)) return transform.GetForward();
	const float x = (input.Down(PlayerAction::QuickRight) ? 1.0f : 0.0f) -
		(input.Down(PlayerAction::QuickLeft) ? 1.0f : 0.0f);
	const float z = (input.Down(PlayerAction::QuickForward) ? 1.0f : 0.0f) -
		(input.Down(PlayerAction::QuickBackward) ? 1.0f : 0.0f);
	return fabsf(x) > eps || fabsf(z) > eps ? GetCameraRelativeDirection(x, z) : Vector3::Zero;
}

void Player::UpdateDodgeInputBuffer(const Vector3& direction)
{
	savedInputDodgeTimer.Update(Game::Time::unscaledDeltaTime);
	auto* playerInput = GetPlayerInput();
	if (!playerInput || !playerInput->IsActive() || IsDead() || justDodgeSkillActive)
	{
		savedInputDodgeTimer.Stop();
		return;
	}
	if (direction.LengthSquared() <= eps * eps) return;
	savedInputDodge = direction;
	savedInputDodgeTimer.Reset(savedInputDuration);
}

void Player::UpdateLocomotionInput(const InputContext& input, float inputLength, InputMode mode, bool dodgePressed)
{
	crouching = mode == InputMode::Movement && input.Held(PlayerAction::Crouch) &&
		!input.Down(PlayerAction::Attack) && !dodgePressed;
	UpdateMoveDirection(input, inputLength, mode);
	UpdateMovementAnimation(input, inputLength, mode);
}

float Player::GetJustDodgeInputRemaining() const
{
	if (!justDodgeTriggered || justDodgeSkillActive || IsDead() || !anim) return 0.0f;
	return anim->GetCallbackRemainingTime("DodgeInput");
}

void Player::UpdateDodgeState(InputMode mode)
{
	// 歩行へ戻った後まで、固定クールタイムだけが残らないようにする。
	if (dodgeWasActive && mode != InputMode::Dodge) dodgeCooldownTimer.Stop();
	dodgeWasActive = mode == InputMode::Dodge;

	// ジャスト回避から派生したスキル中は、残像と同じく無敵もアニメーション終了まで延長する
	if (justDodgeSkillActive &&
		mode != InputMode::Skill &&
		mode != InputMode::Dodge)
	{
		justDodgeSkillActive = false;
		justDodgeSkillTarget.reset();
		lockOnComponent->SetRotationPaused(false);
	}
	if (mode != InputMode::Dodge) justDodgeWindowActive = false;
	dodgeInvincible = justDodgeWindowActive || justDodgeSkillActive;
	if (mode != InputMode::Dodge && !justDodgeSkillActive)
	{
		justDodgeTriggered = false;
		justDodgeAttacker = nullptr;
	}
}

Vector3 Player::GetCameraRelativeDirection(float inputX, float inputZ) const
{
	const float cameraYaw = cameraController ? cameraController->GetCameraYaw() : 0.0f;
	const float sinYaw = sinf(cameraYaw);
	const float cosYaw = cosf(cameraYaw);
	const float worldX = inputX * cosYaw + inputZ * sinYaw;
	const float worldZ = inputX * -sinYaw + inputZ * cosYaw;

	Vector3 direction(worldX, 0.0f, worldZ);
	direction.Normalize();
	return direction;
}

void Player::UpdateMoveDirection(const InputContext& input, float inputLength, InputMode mode)
{
	if (inputLength <= 0.1f) return;

	const Vector3 moveDirection = GetCameraRelativeDirection(input.moveX, input.moveZ);
	if (!justDodgeSkillActive) lockOnComponent->ReleaseIfMovingAway(moveDirection);
	if (mode != InputMode::Movement || justDodgeSkillActive) return;

	const float turnSpeed = input.Held(PlayerAction::Sprint) ? 8.0f : 12.0f;
	const float targetYaw = atan2f(moveDirection.x, moveDirection.z);
	const Quaternion targetRotation = Quaternion::CreateFromYawPitchRoll(targetYaw, 0.0f, 0.0f);

	const float deltaTime = Game::Time::deltaTime;
	const float remainingAngle = expf(-turnSpeed * deltaTime);
	const float turnAmount = 1.0f - remainingAngle;
	const Quaternion nextRotation = Quaternion::Slerp(transform.rotation, targetRotation, turnAmount);
	transform.SetRotation(nextRotation);
}

void Player::UpdateMovementAnimation(const InputContext& input, float inputLength, InputMode mode)
{
	// 移動要求は常に渡し、アクションを解除できる進行度はAnimatorの遷移条件で判定する。
	const bool sprintRequested = !crouching && input.Held(PlayerAction::Sprint) && inputLength > 0.1f;
	sprinting = mode == InputMode::Movement && sprintRequested;
	const float speedParam = inputLength >= 0.1f ? (sprintRequested ? 1.5f : inputLength) : 0.0f;

	anim->SetFloat("Speed", speedParam);
	anim->SetBool("IsSprinting", sprintRequested);
	anim->SetBool("IsCrouching", crouching);
	anim->SetBool("IsDead", IsDead());
	anim->SetBool("IsJustDodge", justDodgeSkillActive);
	if (motor)
	{
		// 水に入ってたらゆっくり
		float rootMotionScale = crouching ? crouchRootMotionScale : 1.0f;
		if (isInWater)
		{
			rootMotionScale *= waterMoveSpeedScale;
		}
		else if (mode == InputMode::Dodge && !justDodgeSkillActive)
		{
			rootMotionScale *= 1.0f + (input.quickShiftHeldTime * 3.0f);
		}
		motor->SetRootMotionScale(rootMotionScale);
	}

	anim->SetPlaybackSpeedScale(isInWater ? 0.8f : 1.0f);
}

bool Player::CanContinueJustDodgeSkill() const
{
	if (IsDead() || !justDodgeSkillActive || !anim || IsJustDodgeSkillContinuationQueued()) return false;
	Actor* target = lockOnComponent ? lockOnComponent->GetTarget() : nullptr;
	return target && target->CompareTag("Enemy") && anim->GetCallbackRemainingTime("SkillContinueWindow") > 0.0f;
}

float Player::GetJustDodgeSkillInputRemaining() const
{
	return CanContinueJustDodgeSkill() ? anim->GetCallbackRemainingTime("SkillContinueWindow") : 0.0f;
}

void Player::HandleAttackInput(const InputContext& input)
{
	const bool attackDown = input.Down(PlayerAction::Attack);
	const bool canSaveAttack = dodgeWasActive || justDodgeSkillActive;
	auto* playerInput = GetPlayerInput();
	if (!canSaveAttack || !playerInput || !playerInput->IsActive() || IsDead())
		savedInputAttackTimer.Stop();
	else if (attackDown)
		savedInputAttackTimer.Reset(savedInputDuration);

	const bool skillContinuationWindow = anim->GetCallbackRemainingTime("SkillContinueState") > 0.0f;
	// 一段目で敵を倒していても、受付前に次のロックオン対象を確保する。
	if (skillContinuationWindow && justDodgeSkillActive && lockOnComponent)
		lockOnComponent->LockOnNearestEnemy();
	if (!skillContinuationWindow) anim->SetBool("SkillContinue", false);
	if (!attackDown && !savedInputAttackTimer.IsRunning()) return;
	if (skillContinuationWindow)
	{
		if (CanContinueJustDodgeSkill())
		{
			anim->SetBool("SkillContinue", true);
			savedInputAttackTimer.Stop();
		}
		return;
	}

	Actor* target = GetJustDodgeTarget();
	const bool canUseSkill = justDodgeTriggered && target &&
		!justDodgeSkillActive && !IsDead();
	if (canUseSkill)
	{
		savedInputAttackTimer.Stop();
		StartJustDodgeSkill(target);
		return;
	}

	if (attackDown) anim->SetTrigger("Attack");
}

Actor* Player::GetJustDodgeTarget() const
{
	if (!justDodgeTriggered) return nullptr;
	const auto* manager = ActorManager::GetActive();
	if (!manager || !manager->Contains(justDodgeAttacker)) return nullptr;
	if (!justDodgeAttacker->IsActive() || justDodgeAttacker->IsPendingDestroy()) return nullptr;

	const auto* entity = dynamic_cast<const Entity*>(justDodgeAttacker);
	if (entity && entity->IsDead()) return nullptr;
	return justDodgeAttacker;
}

void Player::StartJustDodgeSkill(Actor* target)
{
	if (!target || !anim || IsDead()) return;
	anim->SetBool("IsJustDodge", true);
	anim->SetTrigger("Attack");
}

void Player::FinishMovie()
{
	savedInputAttackTimer.Stop();
	justDodgeSkillActive = false;
	justDodgeSkillTarget.reset();
	justDodgeTriggered = false;
	justDodgeAttacker = nullptr;
	justDodgeWindowActive = false;
	dodgeInvincible = false;
	dodgeWasActive = false;
	savedInputDodgeTimer.Stop();
	attackContacts.clear();
	knockBackVelocity = Vector3::Zero;
	if (motor) motor->SetExternalVelocity(Vector3::Zero);
	if (lockOnComponent)
	{
		lockOnComponent->SetRotationPaused(false);
		lockOnComponent->SetAimActive(false);
	}
	if (!anim) return;
	anim->SetBool("IsJustDodge", false);
	anim->SetFloat("Speed", 0.0f);
	anim->ResetTriggers();
	anim->PlayState("Idle");
}

void Player::ActivateJustDodgeSkill()
{
	if (!justDodgeSkillActive || IsDead()) return;

	// 必殺技ステートの開始コールバック。離脱後の対象の位置へ向き直す。
	auto target = justDodgeSkillTarget.lock();
	const auto* manager = ActorManager::GetActive();
	if (target && manager && manager->Contains(target.get()) && target->IsActive() && !target->IsPendingDestroy())
	{
		Vector3 direction = target->transform.position - transform.position;
		direction.y = 0.0f;
		if (direction.LengthSquared() > eps * eps)
		{
			const float targetYaw = atan2f(direction.x, direction.z);
			transform.SetRotation(Quaternion::CreateFromYawPitchRoll(targetYaw, 0.0f, 0.0f));
		}
	}
	lockOnComponent->SetRotationPaused(true);

	const float skillDuration = 0.5f;
	if (afterimage) afterimage->Play(skillDuration); // ずつきまで
	// SP攻撃の入りだけを遅くして、以降は通常速度に戻す
	constexpr float skillTimeScale = 0.45f;
	constexpr float skillSlowDuration = 0.18f;
	TimeScaleController::Request(skillSlowDuration, skillTimeScale);
	anim->SetFloat("Speed", 0.0f);
	anim->SetBool("IsSprinting", false);
	anim->SetBool("IsJustDodge", true);
	sprinting = false;
	if (cameraController)
		cameraController->RequestSkillFocus(skillDuration);
	PostProcessController::Instance().RequestSkillStart();

}

// 被ダメージとジャスト回避

void Player::TakeDamage(const DamageData& damageData)
{
	// Aracoreが全員倒されていれば、クリア後のダメージを無効にする。
	if (const auto* manager = ActorManager::GetActive())
	{
		bool bossExists = false;
		bool allBossesDead = true;
		for (auto* actor : manager->GetActors())
		{
			const auto* boss = dynamic_cast<const Aracore*>(actor);
			if (!boss || !boss->IsActive()) continue;
			bossExists = true;
			if (!boss->IsDead())
			{
				allBossesDead = false;
				break;
			}
		}
		if (bossExists && allBossesDead) return;
	}

	Actor* attacker = damageData.attackerCollider
		? dynamic_cast<Actor*>(damageData.attackerCollider->GetOwner())
		: nullptr;
	const auto* attackerEntity = dynamic_cast<const Entity*>(attacker);
	if (attackerEntity && attackerEntity->IsDead()) return;
	if (damageData.attackerCollider && damageData.attackerCollider->GetLayerId() == Layers::Get("EnemyAtk") &&
		!IsEnemyAttackActive(attacker, damageData.attackerCollider)) return;
	if (dodgeInvincible) // 回避中
	{
		// 敵の攻撃がAtkかどうか(有効かどうか)
		if (IsEnemyAttackActive(attacker, damageData.attackerCollider))
		{
			// ジャスト回避
			if (!justDodgeTriggered && !justDodgeSkillActive)
				TriggerJustDodge(attacker);
		}
		return;
	}

	
	if (IsTutorial())
	{
		DamageData tutorialDamage = damageData;
		tutorialDamage.damage = 0.0f;
		Entity::TakeDamage(tutorialDamage);
	}

	Entity::TakeDamage(damageData);
}

bool Player::IsEnemyAttackActive(const Actor* enemy, const PhysicsComponent* collider) const
{
	if (!enemy || !collider) return false;
	if (!enemy->IsActive() || enemy->IsPendingDestroy()) return false;
	if (!enemy->CompareTag("Enemy")) return false;
	if (collider->GetOwner() != enemy || !collider->IsActive()) return false;
	if (collider->GetLayerId() != Layers::Get("EnemyAtk")) return false;
	const auto* entity = dynamic_cast<const Entity*>(enemy);
	return !entity || !entity->IsDead();
}

void Player::OnDamaged(const DamageData& damageData)
{
	if (motor) motor->SetExternalVelocity(knockBackVelocity);

	justDodgeSkillTarget.reset();
	healthRecoveryTimer.Reset();
	CameraEffectController::Request(0.13f, 0.07f);
	PostProcessController::Instance().RequestDamagedVignette(
		0.7f, 0.6f, 0.17f, Easing::Type::InSine, Easing::Type::OutCubic);
	GamePadVib::Instance().Vibrate(0.2f, 0.2f, 0.1f);

	// 本来はanimatorに任せたほうがいいとは思う
	if (damageData.hitPosition.has_value())
	{
		// 敵の位置に応じてアニメーション再生
		Vector3 dir = damageData.hitPosition.value() - transform.position;
		dir.Normalize();

		float dot = transform.GetRight().Dot(dir);

		if (dot >= 0.0f)
		{
			anim->SetTrigger("Hit_R");
		}
		else
		{
			anim->SetTrigger("Hit_L");
		}
	}
	else
	{
		if (damageData.targetCollider) anim->SetTrigger("Hit_R");
	}
	lockOnComponent->PauseRotation(0.15f);

	inBattleTimer.Reset(BattleTimerDuration);
}

void Player::TriggerJustDodge(Actor* attacker)
{
	if (justDodgeTriggered || justDodgeSkillActive || !justDodgeWindowActive) return;
	justDodgeAttacker = attacker;
	justDodgeTriggered = true;
	vmdl->GetRenderer()->PlaySoundSource("JUSTDODGE");
	vmdl->GetRenderer()->PlayParticleEmitter("JUSTDODGE");
	if (afterimage) afterimage->Play(0.5f);

	CameraEffectController::Request(0.13f, 0.045f);
	CameraEffectController::RequestFovOffset(0.24f, 8.0f);
	TimeScaleController::Request(0.20f, 0.03f);
	PostProcessController::Instance().RequestJustDodge();
	GamePadVib::Instance().Vibrate(0.5f, 0.5f, 0.2f);

	// HP0でも成功演出を成立させたうえで、撃破ムービーを要求する
	if (auto* boss = dynamic_cast<Aracore*>(attacker))
		if (boss->GetLife() <= 0.0f) boss->RequestDefeatMovie();
}

// 攻撃の接触とダメージ

void Player::OnTriggerEnter(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	if (!self || !other) return;
	if (IsDead() || !self->IsActive() || !other->IsActive()) return;

	// 体に敵の攻撃が触れたときは、ジャスト回避を判定する。
	const bool bodyContact = self->GetLayerId() == Layers::Get("Player");
	if (bodyContact && dodgeInvincible && !justDodgeSkillActive)
	{
		Actor* attacker = dynamic_cast<Actor*>(other->GetOwner());
		if (IsEnemyAttackActive(attacker, other)) TriggerJustDodge(attacker);
	}

	// 攻撃コライダーの接触は、敵へのダメージ処理へ渡す。
	if (self->GetLayerId() == Layers::Get("PlayerAtk"))
		HandleAttackContact(self, other, point, normal);
}

void Player::HandleAttackContact(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	Entity* target = dynamic_cast<Entity*>(other->GetOwner());
	if (!target || target->IsDead()) return;
	if (!target->IsActive() || target->IsPendingDestroy()) return;
	bool isEnemy = target->CompareTag("Enemy");
	bool isCrystal = target->CompareTag("Crystal");
	if (!isEnemy && !isCrystal) return;

	auto* attack = dynamic_cast<VMDLColliderComponent*>(self);
	if (!attack) return;
	if (!RegisterAttackContact(self, other, target)) return;

	Vector3 hitPosition = point;
	Vector3 hitNormal = normal;
	ResolveAttackHit(attack, target, hitPosition, hitNormal);

	const bool skillAttack = justDodgeSkillActive || anim->GetCallbackRemainingTime("SkillInput") > 0.0f;
	const bool kick = self->CompareName("kick");
	const float damage = GetAttackDamage(target, skillAttack, kick);
	target->TakeDamage({
		.damage = damage,
		.knockBackPower = 0.0f,
		.isForceDamage = skillAttack,
		.specialAttack = skillAttack,
		.attackerCollider = self,
		.targetCollider = other,
		.hitPosition = hitPosition,
		.hitNormal = hitNormal,
	});

	inBattleTimer.Reset(BattleTimerDuration);

	float requestStopTime = 0.09f;
	float requestVibPower = 0.3f;

	PlayAttackHitEffect(hitPosition);
	if (skillAttack)
	{
		requestStopTime += 0.2f;
		PostProcessController::Instance().RequestSkillHit();
	}
	else if (!target->IsDead())
	{
		if (target->GetLife() - damage < 0)
		{
			requestStopTime *= 2.0f;
			requestVibPower *= 1.5f;
		}
		lockOnComponent->LockOn(target);
	}

	if (isCrystal)
		requestStopTime *= 0.3f;

	TimeScaleController::Request(requestStopTime, 0.0f);
	GamePadVib::Instance().Vibrate(requestVibPower, requestVibPower, requestStopTime);
}

bool Player::RegisterAttackContact(PhysicsComponent* attack, PhysicsComponent* other, Actor* target)
{
	// 同じ攻撃で同じ敵に触れている間は一回。別の攻撃や再接触は受け付ける。
	AttackContact& contact = attackContacts[attack][target];
	const bool alreadyTouching = !contact.target.expired() && !contact.colliders.empty();
	if (contact.target.expired()) contact.colliders.clear();
	contact.target = target->weak_from_this();
	contact.colliders.insert(other);
	return !alreadyTouching;
}

void Player::ResolveAttackHit(
	VMDLColliderComponent* attack, Actor* target, Vector3& hitPosition, Vector3& hitNormal)
{
	const Vector3 rayOrigin = attack->GetWorldPosition();
	Vector3 rayDirection = hitPosition - rayOrigin;
	if (rayDirection.LengthSquared() <= eps)
		rayDirection = target->transform.position - rayOrigin;
	if (rayDirection.LengthSquared() <= eps) return;

	const float contactDistance = rayDirection.Length();
	const float rayDistance = contactDistance * 2.0f + 2.0f;
	rayDirection.Normalize();

	PhysicsManager::PhysicsRaycastHit hit;
	const bool foundHit = PhysicsManager::Instance().Raycast(
		rayOrigin, rayDirection, rayDistance, hit, attack->GetLayerId(), this);
	if (!foundHit) return;

	hitPosition = hit.position;
	hitNormal = -hit.normal;
}

float Player::GetAttackDamage(const Entity* target, bool skillAttack, bool kick) const
{
	if (skillAttack)
	{
		if (dynamic_cast<const Deer*>(target)) return target->GetLife();
		return 200.0f;
	}

	if (kick) return Random::Range(45.0f, 55.0f);
	return Random::Range(30.0f, 40.0f);
}

void Player::OnTriggerExit(PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	auto attack = attackContacts.find(self);
	if (attack == attackContacts.end()) return;
	for (auto& [actor, contact] : attack->second) contact.colliders.erase(other);
	std::erase_if(attack->second, [](const auto& target) {
		return target.second.colliders.empty();
	});
	if (attack->second.empty()) attackContacts.erase(attack);
}

void Player::PlayAttackHitEffect(const Vector3& position)
{
	if (!attackHitEffect || !attackHitEffect->IsValid()) return;
	attackHitEffect->Play(position, 0.15f);
}

void Player::QuickShift(const Vector3& direction, bool force)
{
	if (!anim || IsDead()) return;
	if (!force && (dodgeCooldownTimer.GetRemaining() > 0.0f || justDodgeSkillActive)) return;

	Vector3 dodgeDirection = direction;
	dodgeDirection.y = 0.0f;
	if (dodgeDirection.LengthSquared() <= eps * eps) return;
	dodgeDirection.Normalize();

	// 向きを判断
	const float localRight = dodgeDirection.Dot(transform.GetRight());
	const float localForward = dodgeDirection.Dot(transform.GetForward());
	const char* trigger;
	if (fabsf(localForward) >= fabsf(localRight)) trigger = localForward >= 0.0f ? "QF" : "QB" /*わけがわからないよ*/;
	else trigger = localRight >= 0.0f ? "QR" : "QL";

	anim->SetTrigger(trigger);
}

// 回復と死亡演出

void Player::UpdateHealth()
{
	if (IsDead() || life >= maxLife || IsInBattle())
	{
		healthRecoveryTimer.Reset();
		return;
	}

	const auto recoveryCount = healthRecoveryTimer.TickCount();
	for (std::size_t i = 0; i < recoveryCount && life < maxLife; ++i)
		Heal(healthRecoveryAmount);
}

void Player::OnDead(const DamageData& damageData)
{
	savedInputDodgeTimer.Stop();
	savedInputAttackTimer.Stop();
	justDodgeSkillTarget.reset();
	justDodgeWindowActive = false;
	justDodgeAttacker = nullptr;
	deathSequenceActive = true;
	deathReloadRequested = false;
	deathSequenceTimer.Reset();
	healthRecoveryTimer.Reset();
	sprinting = false;
	if (anim) anim->SetBool("IsDead", true);
	lockOnComponent->ClearTarget();
	lockOnComponent->SetActive(false);

	CameraEffectController::Request(0.45f, 0.09f);
	TimeScaleController::Request(0.45f, 0.0f);
}

void Player::OnHeal(float amount)
{
	// 回復エフェクト
	vmdl->GetRenderer()->PlayParticleEmitter("HEAL");
}

void Player::UpdateDeathSequence()
{
	deathSequenceTimer.Advance(Game::Time::unscaledDeltaTime);
	const float progress = std::clamp(
		deathSequenceTimer.GetElapsed() / deathVignetteDuration, 0.0f, 1.0f);
	constexpr float maximumVignetteProgress = 0.3f;
	PostProcessController::Instance().RequestDeathVignette(
		Easing::Evaluate(progress, Easing::Type::InSine) * maximumVignetteProgress);

	if (progress >= 1.0f && !deathReloadRequested)
	{
		deathReloadRequested =
			SceneManager::Instance().LoadScene<TestPlayScene>();
	}
}
