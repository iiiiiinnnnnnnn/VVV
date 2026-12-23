#include "Player.h"

#include <InputKit/InputKit.h>
#include <ProfileKit/ProfileKit.h>

#include "PlayerInput.h"
#include "Application/Time/GameTime.h"
#include "Application/Tools/GamePadVib.h"
#include "Gameplay/Actor/Aracore.h"
#include "Gameplay/Actor/Deer.h"
#include "Gameplay/Camera/ThirdPersonCameraController.h"
#include "Gameplay/Component/CharacterMotorComponent.h"
#include "Gameplay/Component/LockOnComponent.h"
#include "Gameplay/Scene/CameraEffectController.h"
#include "Gameplay/Scene/PostProcessController.h"
#include "Gameplay/Scene/SceneManager.h"
#include "Gameplay/Scene/TestPlayScene.h"
#include "Gameplay/Scene/TimeScaleController.h"
#include "Gameplay/Stage/Component/StageLoader.h"
#include "Physics/Collider/VMDLColliderComponent.h"
#include "Physics/Core/PhysicsManager.h"
#include "Rendering/Component/AfterimageComponent.h"
#include "Rendering/Component/Terrain.h"
#include "Rendering/Component/VMDLModelComponent.h"
#include "Rendering/Effect/Effect.h"
#include "Rendering/Effect/EffectManager.h"

// 生成・初期化・終了処理

Player::Player() : Entity("Player", "Player", true, Transform(), 200.0f, 200.0f)
{
}

Player::~Player()
{
	Uninit();
}

void Player::OnAwake()
{
	// モデル・アニメーションの初期化
	{
		// VMDL読み込み
		vmdl = AddComponent<VMDL>("Player/CombatGirls_Sword_Shield");
		vmdl->Awake();
		model = vmdl->Get_sharedModel();
		vmdl->Set_autoUpdateTransform(false);
		vmdl->SetModelYawOffset(RAD(180.0f)); // モデルの前後方向を補正

		// Animatorは取得済みのモデルを使用する
		anim = AddComponent<Animator>(model);
		vmdl->BuildFootIK(anim);
		anim->Load("Player");

		// 地形に合わせて足音を切り替えるために保持
		footSound = vmdl->GetSoundSource("FOOTSTEP");
	}

	// キャラクターコントローラー・移動処理の初期化
	{
		const float capsuleHeight = ccTotalHeight.get() - ccRadius.get() * 2.0f;

		cc = AddComponent<CharacterController>(Layers::Get("Player"), ccRadius.get(), capsuleHeight);

		cc->SetStepOffset(ccStepOffset.get());
		cc->SetSlopeLimitDeg(ccSlopeLimitDeg.get());
		cc->Set_contactOffset(ccContactOffset.get());
		cc->SetOwnerAnchorAtCenter(false);
		cc->SetOwnerAnchorOffsetY(0.0f);
		cc->SetConstrainedClimbing(true);

		// キャラクターモータ
		motor = AddComponent<CharacterMotorComponent>(anim, cc);
		motor->SetRootMotionNode("root");
	}

	// 被弾後の無敵時間をプレイヤー用に設定する
	Get_cooldowns().DamageCooldownDuration = 1.5f;

	// 近くの敵を注視する
	{
		auto lookAt = AddComponent<LookAt>(model.get(), "head", "neck_01");
		lookAt->Set_filterTags({"Enemy"});
	}

	// 攻撃時の照準補助と旋回を管理する
	lockOnComponent = AddComponent<LockOnComponent>();
	lockOnComponent->Set_acquireRange(10.0f);
	lockOnComponent->Set_lostRange(20.0f);
	lockOnComponent->Set_rotationSpeed(6.0f);

	// アニメーションコールバックの登録
	{
		// 攻撃や被弾への遷移時にロックオンと旋回状態を更新する
		anim->AddCallbackFunc("LockOnAttack",
			[this](const Animator::State&) {
				savedInputAttackTimer.Stop();
				if (!justDodgeSkillActive.get()) lockOnComponent->LockOnNearestEnemy();
				lockOnComponent->Set_aimActive(true);
				lockOnComponent->Set_rotationPaused(justDodgeSkillActive.get());
			},
			{});
		anim->AddCallbackFunc("LockOnHit",
			[this](const Animator::State&) {
				lockOnComponent->Set_aimActive(false);
				lockOnComponent->Set_rotationPaused(true);
			},
			{});
		anim->AddCallbackFunc("LockOnIdle",
			[this](const Animator::State&) {
				lockOnComponent->Set_aimActive(false);
				lockOnComponent->Set_rotationPaused(justDodgeSkillActive.get());
			},
			{});

		anim->AddCallbackFunc("DodgeStart",
			[this](const Animator::State&) {
				savedInputDodgeTimer.Stop();
				dodgeCooldownTimer.Reset(dodgeCooldownDuration.get());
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
			},
			{});

		anim->AddCallbackFunc("JustDodgeRetreatStart",
			[this](const Animator::State&) {
				Actor* target = GetJustDodgeTarget();
				if (!target) return;

				Vector3 direction = target->transform.position - transform.position;
				direction.y = 0.0f;
				if (direction.LengthSquared() > eps * eps)
					transform.SetRotation(
						Quaternion::CreateFromYawPitchRoll(atan2f(direction.x, direction.z), 0.0f, 0.0f));
				if (cameraController) cameraController->RequestAlignToPlayerForward();
				justDodgeTriggered = false;
				justDodgeSkillTarget = target->weak_from_this();
				justDodgeSkillActive = true;
				savedInputAttackTimer.Stop();
				savedInputDodgeTimer.Stop();
				dodgeInvincible = true;
				crouching = false;
				sprinting = false;
				dodgeCooldownTimer.Reset(dodgeCooldownDuration.get());
				lockOnComponent->LockOn(target);
				lockOnComponent->Set_rotationPaused(true);
				anim->SetFloat("Speed", 0.0f);
				anim->SetBool("IsSprinting", false);
				anim->SetBool("IsCrouching", false);
			},
			{});

		anim->AddCallbackFunc(
			"DodgeInvincible",
			[this](const Animator::State&) {
				justDodgeWindowActive = true;
				dodgeInvincible = true;
			},
			[this](const Animator::State&) {
				justDodgeWindowActive = false;
				dodgeInvincible = justDodgeSkillActive.get();
			});

		anim->AddCallbackFunc("JustDodgeSkillStart", [this](const Animator::State&) { ActivateJustDodgeSkill(); }, {});

		anim->AddCallbackFunc("SkillContinueState", {}, {});
		anim->AddCallbackFunc("SkillContinueWindow", {}, {});
		anim->AddCallbackFunc("SkillContinueStart",
			[this](const Animator::State&) {
				Actor* target = lockOnComponent ? lockOnComponent->Get_target() : nullptr;
				if (!target || !target->CompareTag("Enemy")) return;

				justDodgeSkillTarget = target->weak_from_this();
				Vector3 direction = target->transform.position - transform.position;
				direction.y = 0.0f;
				if (direction.LengthSquared() > eps * eps)
					transform.SetRotation(
						Quaternion::CreateFromYawPitchRoll(atan2f(direction.x, direction.z), 0.0f, 0.0f));
			},
			{});

		anim->AddCallbackFunc(
			"MovementInput", {}, {}, [this](const Animator::State&) { UpdateInput(InputMode::Movement); });
		anim->AddCallbackFunc(
			"ActionInput", {}, {}, [this](const Animator::State&) { UpdateInput(InputMode::Action); });
		anim->AddCallbackFunc("DodgeInput", {}, {}, [this](const Animator::State&) { UpdateInput(InputMode::Dodge); });
		anim->AddCallbackFunc("SkillInput", {}, {}, [this](const Animator::State&) { UpdateInput(InputMode::Skill); });
		anim->BindCallbacks();
	}

	// 残像
	afterimage = AddComponent<AfterimageComponent>(model);

	// 攻撃時エフェクト
	attackHitEffect = EffectManager::Instance().LoadEffect("critical");
	attackHitEffect->SetBillboard(true);

	// HPゲージの追尾ノード
	hpGaugeNodeIndex = model->GetNodeIndex("spine_02");
}

void Player::OnUninit()
{
	// エフェクトの描画登録は、退場した時点で解除する
	attackHitEffect.reset();
}

// フレーム更新・インスペクタ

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
	UpdateRole();
	if (dodgeInvincible.get()) PostProcessController::Instance().RequestInvincibilityAura();
	if (motor)
	{
		motor->Set_externalVelocity(knockBackVelocity);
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

	if (ImGui::Button("役職を 剣士 に変更", {-1.0f, 30}))
	{
		Set_role(Role::Sword);
	}

	if (ImGui::Button("役職を 斧使い に変更", {-1.0f, 30}))
	{
		Set_role(Role::Axe);
	}
}

// 外部操作・描画情報

void Player::SetSpawnTransform(const Transform& spawnTransform)
{
	transform.position = spawnTransform.position;
	transform.rotation = spawnTransform.rotation;
	if (cc) cc->SetFootPosition(spawnTransform.position);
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
	if (motor) motor->Set_externalVelocity(Vector3::Zero);
	if (lockOnComponent)
	{
		lockOnComponent->Set_rotationPaused(false);
		lockOnComponent->Set_aimActive(false);
	}
	if (!anim) return;

	anim->SetBool("IsJustDodge", false);
	anim->SetFloat("Speed", 0.0f);
	anim->ResetTriggers();
	anim->PlayState("Idle");
}

void Player::DeathOfFall()
{
	// 奈落に落ちた場合は上空へ戻し、体力を全回復する
	cc->SetPosition(transform.position.x, 10.0f, transform.position.z);
	Heal(maxLife - life);
}

Vector3 Player::GetHPGaugePosition() const
{
	if (!model || hpGaugeNodeIndex < 0 || hpGaugeNodeIndex >= static_cast<int>(model->Get_nodes().size()))
		return transform.position;
	// 描画メッシュと同じ骨のワールド行列・モデル倍率を使う
	return model->GetScaledAttachmentTransform(model->Get_nodes()[hpGaugeNodeIndex].worldTransform).Translation();
}

void Player::UpdateRole()
{
	if (prevRole.get() != role.get())
	{
		switch (role.get())
		{
		case Role::Sword:
		{
			// 剣士の見た目に切り替える
			vmdl->ApplyMorph("SWORD");
			break;
		}

		case Role::Axe:
		{
			// 斧使いの見た目に切り替える
			vmdl->ApplyMorph("AXE");
			break;
		}
		}

		prevRole = role.get();
	}
}

// 入力・移動

void Player::UpdateInput(InputMode mode)
{
	UpdateDodgeState(mode);

	auto* playerInput = GetPlayerInput();
	const InputContext input =
		playerInput && playerInput->Is_active() && !IsDead() ? playerInput->Poll() : InputContext{};
	const float inputLength = sqrtf(input.moveX * input.moveX + input.moveZ * input.moveZ);
	const Vector3 dodgeDirection = GetDodgeInputDirection(input);

	if (input.Held(PlayerAction::AlignCamera) && cameraController) cameraController->RequestAlignToPlayerForward();

	// 回避方向は移動による旋回より先に確定する
	UpdateSavedInputDodge(dodgeDirection);
	UpdateLocomotionInput(input, inputLength, mode, dodgeDirection.LengthSquared() > eps * eps);
	HandleAttackInput(input);
	if (savedInputDodgeTimer.Get_remaining() > 0.0f) QuickShift(savedInputDodgeDirection.get());
}

void Player::UpdateLocomotionInput(const InputContext& input, float inputLength, InputMode mode, bool dodgePressed)
{
	crouching = mode == InputMode::Movement && input.Held(PlayerAction::Crouch) && !input.Down(PlayerAction::Attack) &&
				!dodgePressed;
	UpdateMoveDirection(input, inputLength, mode);
	UpdateMovementAnimation(input, inputLength, mode);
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
	if (!justDodgeSkillActive.get()) lockOnComponent->ReleaseIfMovingAway(moveDirection);
	if (mode != InputMode::Movement || justDodgeSkillActive.get()) return;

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
	// 移動要求は常に渡し、アクションを解除できる進行度はAnimatorの遷移条件で判定する
	const bool sprintRequested = !crouching.get() && input.Held(PlayerAction::Sprint) && inputLength > 0.1f;
	sprinting = mode == InputMode::Movement && sprintRequested;

	const float speedParam = inputLength >= 0.1f ? (sprintRequested ? 1.5f : inputLength) : 0.0f;

	anim->SetFloat("Speed", speedParam);
	anim->SetBool("IsSprinting", sprintRequested);
	anim->SetBool("IsCrouching", crouching.get());
	anim->SetBool("IsDead", IsDead());
	anim->SetBool("IsJustDodge", justDodgeSkillActive.get());
	if (motor)
	{
		// しゃがみ・水中・回避に応じてルートモーションを補正する
		float rootMotionScale = crouching.get() ? crouchRootMotionScale.get() : 1.0f;
		if (isInWater.get())
		{
			rootMotionScale *= waterMoveSpeedScale.get();
		}
		else if (mode == InputMode::Dodge && !justDodgeSkillActive.get())
		{
			rootMotionScale *= 1.0f + (input.quickShiftHeldTime * 3.0f);
		}

		motor->Set_rootMotionScale(rootMotionScale);
	}

	anim->SetPlaybackSpeedScale(isInWater.get() ? 0.8f : 1.0f);
}

void Player::HandleAttackInput(const InputContext& input)
{
	const bool attackDown = input.Down(PlayerAction::Attack);
	const bool savedInputAttackAllowed = dodgeWasActive.get() || justDodgeSkillActive.get();
	auto* playerInput = GetPlayerInput();
	if (!playerInput || !playerInput->Is_active() || IsDead()) savedInputAttackTimer.Stop();
	else if (savedInputAttackAllowed && attackDown) savedInputAttackTimer.Reset(savedInputDuration.get());

	const bool skillContinuationWindow = anim->GetCallbackRemainingTime("SkillContinueState") > 0.0f;
	// 一段目で敵を倒していても、受付前に次のロックオン対象を確保する
	if (skillContinuationWindow && justDodgeSkillActive.get() && lockOnComponent) lockOnComponent->LockOnNearestEnemy();
	if (!skillContinuationWindow) anim->SetBool("SkillContinue", false);
	if (!attackDown && !savedInputAttackTimer.Is_running()) return;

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

	const bool canUseSkill = justDodgeTriggered.get() && target && !justDodgeSkillActive.get() && !IsDead();
	if (canUseSkill)
	{
		savedInputAttackTimer.Stop();
		StartJustDodgeSkill(target);

		return;
	}

	anim->SetTrigger("Attack");
}

// 回避・ジャスト回避

void Player::QuickShift(const Vector3& direction, bool force)
{
	if (!anim || IsDead()) return;

	if (!force && (dodgeCooldownTimer.Get_remaining() > 0.0f || justDodgeSkillActive.get())) return;

	Vector3 dodgeDirection = direction;
	dodgeDirection.y = 0.0f;
	if (dodgeDirection.LengthSquared() <= eps * eps) return;

	dodgeDirection.Normalize();

	// ローカル前後・左右方向の内積を比較して回避方向を選ぶ
	const float localRight = dodgeDirection.Dot(transform.GetRight());
	const float localForward = dodgeDirection.Dot(transform.GetForward());
	const char* trigger;
	if (fabsf(localForward) >= fabsf(localRight)) trigger = localForward >= 0.0f ? "QF" : "QB";
	else trigger = localRight >= 0.0f ? "QR" : "QL";

	anim->SetTrigger(trigger);
}

Vector3 Player::GetDodgeInputDirection(const InputContext& input) const
{
	if (input.Down(PlayerAction::QuickDefaultForward)) return transform.GetForward();

	const float x =
		(input.Down(PlayerAction::QuickRight) ? 1.0f : 0.0f) - (input.Down(PlayerAction::QuickLeft) ? 1.0f : 0.0f);
	const float z = (input.Down(PlayerAction::QuickForward) ? 1.0f : 0.0f) -
					(input.Down(PlayerAction::QuickBackward) ? 1.0f : 0.0f);
	return fabsf(x) > eps || fabsf(z) > eps ? GetCameraRelativeDirection(x, z) : Vector3::Zero;
}

void Player::UpdateSavedInputDodge(const Vector3& direction)
{
	savedInputDodgeTimer.Update(Game::Time::unscaledDeltaTime);

	auto* playerInput = GetPlayerInput();
	if (!playerInput || !playerInput->Is_active() || IsDead() || justDodgeSkillActive.get())
	{
		savedInputDodgeTimer.Stop();

		return;
	}
	if (direction.LengthSquared() <= eps * eps) return;

	savedInputDodgeDirection = direction;
	savedInputDodgeTimer.Reset(savedInputDuration.get());
}

void Player::UpdateDodgeState(InputMode mode)
{
	// 歩行へ戻った後まで、固定クールタイムだけが残らないようにする
	if (dodgeWasActive.get() && mode != InputMode::Dodge) dodgeCooldownTimer.Stop();
	dodgeWasActive = mode == InputMode::Dodge;

	// ジャスト回避から派生したスキル中は、残像と同じく無敵もアニメーション終了まで延長する
	if (justDodgeSkillActive.get() && mode != InputMode::Skill && mode != InputMode::Dodge)
	{
		justDodgeSkillActive = false;
		justDodgeSkillTarget.reset();
		lockOnComponent->Set_rotationPaused(false);
	}
	if (mode != InputMode::Dodge) justDodgeWindowActive = false;
	dodgeInvincible = justDodgeWindowActive.get() || justDodgeSkillActive.get();
	if (mode != InputMode::Dodge && !justDodgeSkillActive.get())
	{
		justDodgeTriggered = false;
		justDodgeAttacker = nullptr;
	}
}

float Player::GetJustDodgeInputRemaining() const
{
	if (!justDodgeTriggered.get() || justDodgeSkillActive.get() || IsDead() || !anim) return 0.0f;

	return anim->GetCallbackRemainingTime("DodgeInput");
}

Actor* Player::GetJustDodgeTarget() const
{
	if (!justDodgeTriggered.get()) return nullptr;

	if (!Actor::IsRegistered(justDodgeAttacker)) return nullptr;

	if (!justDodgeAttacker->Is_active() || justDodgeAttacker->IsPendingDestroy()) return nullptr;

	const auto* entity = dynamic_cast<const Entity*>(justDodgeAttacker);
	if (entity && entity->IsDead()) return nullptr;

	return justDodgeAttacker;
}

void Player::TriggerJustDodge(Actor* attacker)
{
	if (justDodgeTriggered.get() || justDodgeSkillActive.get() || !justDodgeWindowActive.get()) return;

	justDodgeAttacker = attacker;
	justDodgeTriggered = true;
	vmdl->Get_renderer()->PlaySoundSource("JUSTDODGE");
	vmdl->Get_renderer()->PlayParticleEmitter("JUSTDODGE");
	if (afterimage) afterimage->Play(0.5f);

	CameraEffectController::Request(0.13f, 0.045f);
	CameraEffectController::RequestFovOffset(0.24f, 8.0f);
	TimeScaleController::Request(0.20f, 0.03f);
	PostProcessController::Instance().RequestJustDodge();
	GamePadVib::Instance().Vibrate(0.5f, 0.5f, 0.2f);

	// HP0でも成功演出を成立させたうえで、撃破ムービーを要求する
	if (auto* boss = dynamic_cast<Aracore*>(attacker))
		if (boss->Get_life() <= 0.0f) boss->RequestDefeatMovie();
}

void Player::StartJustDodgeSkill(Actor* target)
{
	if (!target || !anim || IsDead()) return;

	anim->SetBool("IsJustDodge", true);
	anim->SetTrigger("Attack");
}

void Player::ActivateJustDodgeSkill()
{
	if (!justDodgeSkillActive.get() || IsDead()) return;

	// 必殺技ステートの開始コールバック離脱後の対象の位置へ向き直す
	auto target = justDodgeSkillTarget.lock();
	if (target && Actor::IsRegistered(target.get()) && target->Is_active() && !target->IsPendingDestroy())
	{
		Vector3 direction = target->transform.position - transform.position;
		direction.y = 0.0f;
		if (direction.LengthSquared() > eps * eps)
		{
			const float targetYaw = atan2f(direction.x, direction.z);
			transform.SetRotation(Quaternion::CreateFromYawPitchRoll(targetYaw, 0.0f, 0.0f));
		}
	}

	lockOnComponent->Set_rotationPaused(true);

	const float skillDuration = 0.5f;
	if (afterimage) afterimage->Play(skillDuration); // スキルの攻撃開始まで残像を表示する
	// SP攻撃の入りだけを遅くして、以降は通常速度に戻す
	constexpr float skillTimeScale = 0.45f;
	constexpr float skillSlowDuration = 0.18f;
	TimeScaleController::Request(skillSlowDuration, skillTimeScale);
	anim->SetFloat("Speed", 0.0f);
	anim->SetBool("IsSprinting", false);
	anim->SetBool("IsJustDodge", true);
	sprinting = false;
	if (cameraController) cameraController->RequestSkillFocus(skillDuration);
	PostProcessController::Instance().RequestSkillStart();
}

bool Player::CanContinueJustDodgeSkill() const
{
	if (IsDead() || !justDodgeSkillActive.get() || !anim || IsJustDodgeSkillContinuationQueued()) return false;

	Actor* target = lockOnComponent ? lockOnComponent->Get_target() : nullptr;

	return target && target->CompareTag("Enemy") && anim->GetCallbackRemainingTime("SkillContinueWindow") > 0.0f;
}

float Player::GetJustDodgeSkillInputRemaining() const
{
	return CanContinueJustDodgeSkill() ? anim->GetCallbackRemainingTime("SkillContinueWindow") : 0.0f;
}

// 攻撃判定・戦闘状態

void Player::OnTriggerEnter(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	if (!self || !other) return;

	if (IsDead() || !self->Is_active() || !other->Is_active()) return;

	// 体に敵の攻撃が触れたときは、ジャスト回避を判定する
	const bool bodyContact = self->Get_layerId() == Layers::Get("Player");
	if (bodyContact && dodgeInvincible.get() && !justDodgeSkillActive.get())
	{
		Actor* attacker = dynamic_cast<Actor*>(other->Get_owner());
		if (IsEnemyAttackActive(attacker, other)) TriggerJustDodge(attacker);
	}

	// 攻撃コライダーの接触は、敵へのダメージ処理へ渡す
	if (self->Get_layerId() == Layers::Get("PlayerAtk")) HandleAttackContact(self, other, point, normal);
}

void Player::OnTriggerExit(PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	auto attack = attackContacts.find(self);
	if (attack == attackContacts.end()) return;

	for (auto& [actor, contact] : attack->second) contact.colliders.erase(other);
	std::erase_if(attack->second, [](const auto& target) { return target.second.colliders.empty(); });
	if (attack->second.empty()) attackContacts.erase(attack);
}

void Player::HandleAttackContact(
	PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal)
{
	Entity* target = dynamic_cast<Entity*>(other->Get_owner());
	if (!target || target->IsDead()) return;

	if (!target->Is_active() || target->IsPendingDestroy()) return;

	bool isEnemy = target->CompareTag("Enemy");
	bool isCrystal = target->CompareTag("Crystal");
	if (!isEnemy && !isCrystal) return;

	auto* attack = dynamic_cast<VMDLColliderComponent*>(self);
	if (!attack) return;

	if (!RegisterAttackContact(self, other, target)) return;

	Vector3 hitPosition = point;
	Vector3 hitNormal = normal;
	ResolveAttackHit(attack, target, hitPosition, hitNormal);

	const bool skillAttack = justDodgeSkillActive.get() || anim->GetCallbackRemainingTime("SkillInput") > 0.0f;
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

	inBattleTimer.Reset(BattleTimerDuration.get());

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
		if (target->Get_life() - damage < 0)
		{
			requestStopTime *= 2.0f;
			requestVibPower *= 1.5f;
		}

		lockOnComponent->LockOn(target);
	}

	if (isCrystal) requestStopTime *= 0.3f;

	TimeScaleController::Request(requestStopTime, 0.0f);
	GamePadVib::Instance().Vibrate(requestVibPower, requestVibPower, requestStopTime);
}

bool Player::RegisterAttackContact(PhysicsComponent* attack, PhysicsComponent* other, Actor* target)
{
	// 同じ攻撃で同じ敵に触れている間は一回別の攻撃や再接触は受け付ける
	AttackContact& contact = attackContacts[attack][target];

	const bool alreadyTouching = !contact.target.expired() && !contact.colliders.empty();
	if (contact.target.expired()) contact.colliders.clear();
	contact.target = target->weak_from_this();
	contact.colliders.insert(other);

	return !alreadyTouching;
}

void Player::UpdateAttackContacts()
{
	for (auto& [attack, targets] : attackContacts)
	{
		for (auto& [actor, contact] : targets)
			std::erase_if(contact.colliders, [](PhysicsComponent* collider) {
				return !PhysicsComponent::IsLive(collider) || !collider->Is_active();
			});
		std::erase_if(targets,
			[](const auto& target) { return target.second.target.expired() || target.second.colliders.empty(); });
	}

	std::erase_if(attackContacts, [](const auto& attack) {
		return !PhysicsComponent::IsLive(attack.first) || !attack.first->Is_active() || attack.second.empty();
	});
}

void Player::ResolveAttackHit(VMDLColliderComponent* attack, Actor* target, Vector3& hitPosition, Vector3& hitNormal)
{
	const Vector3 rayOrigin = attack->GetWorldPosition();
	Vector3 rayDirection = hitPosition - rayOrigin;
	if (rayDirection.LengthSquared() <= eps) rayDirection = target->transform.position - rayOrigin;
	if (rayDirection.LengthSquared() <= eps) return;

	const float contactDistance = rayDirection.Length();
	const float rayDistance = contactDistance * 2.0f + 2.0f;
	rayDirection.Normalize();

	PhysicsManager::PhysicsRaycastHit hit;

	const bool foundHit =
		PhysicsManager::Instance().Raycast(rayOrigin, rayDirection, rayDistance, hit, attack->Get_layerId(), this);
	if (!foundHit) return;

	hitPosition = hit.position;
	hitNormal = -hit.normal;
}

float Player::GetAttackDamage(const Entity* target, bool skillAttack, bool kick) const
{
	if (skillAttack)
	{
		if (dynamic_cast<const Deer*>(target)) return target->Get_life();

		return 200.0f;
	}

	if (kick) return Random::Range(45.0f, 55.0f);

	return Random::Range(30.0f, 40.0f);
}

void Player::PlayAttackHitEffect(const Vector3& position)
{
	if (!attackHitEffect || !attackHitEffect->Is_valid()) return;

	attackHitEffect->Play(position, 0.15f);
}

void Player::UpdateBattleStatus()
{
	inBattleTimer.Update(Game::Time::deltaTime);
}

// 被ダメージ

void Player::TakeDamage(const DamageData& damageData)
{
	// Aracoreが全員倒されていれば、クリア後のダメージを無効にする
	bool bossExists = false;
	bool allBossesDead = true;

	for (const auto* boss : Actor::FindAll<Aracore>())
	{
		if (!boss->Is_active()) continue;

		bossExists = true;
		if (!boss->IsDead())
		{
			allBossesDead = false;
			break;
		}
	}
	if (bossExists && allBossesDead) return;

	Actor* attacker =
		damageData.attackerCollider ? dynamic_cast<Actor*>(damageData.attackerCollider->Get_owner()) : nullptr;
	const auto* attackerEntity = dynamic_cast<const Entity*>(attacker);
	if (attackerEntity && attackerEntity->IsDead()) return;

	if (damageData.attackerCollider && damageData.attackerCollider->Get_layerId() == Layers::Get("EnemyAtk") &&
		!IsEnemyAttackActive(attacker, damageData.attackerCollider))
		return;
	if (dodgeInvincible.get()) // 回避中
	{
		// 敵の攻撃がAtkかどうか(有効かどうか)
		if (IsEnemyAttackActive(attacker, damageData.attackerCollider))
		{
			// ジャスト回避
			if (!justDodgeTriggered.get() && !justDodgeSkillActive.get()) TriggerJustDodge(attacker);
		}
		return;
	}

	if (Is_tutorial())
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

	if (!enemy->Is_active() || enemy->IsPendingDestroy()) return false;

	if (!enemy->CompareTag("Enemy")) return false;

	if (collider->Get_owner() != enemy || !collider->Is_active()) return false;

	if (collider->Get_layerId() != Layers::Get("EnemyAtk")) return false;

	const auto* entity = dynamic_cast<const Entity*>(enemy);

	return !entity || !entity->IsDead();
}

void Player::OnDamaged(const DamageData& damageData)
{
	if (motor) motor->Set_externalVelocity(knockBackVelocity);

	justDodgeSkillTarget.reset();
	healthRecoveryTimer.Reset();
	CameraEffectController::Request(0.13f, 0.07f);
	PostProcessController::Instance().RequestDamagedVignette(
		0.7f, 0.6f, 0.17f, Easing::Type::InSine, Easing::Type::OutCubic);
	GamePadVib::Instance().Vibrate(0.2f, 0.2f, 0.1f);

	// 被弾方向に応じたリアクションを再生する
	if (damageData.hitPosition.has_value())
	{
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

	inBattleTimer.Reset(BattleTimerDuration.get());
}

// 水中・回復・死亡演出

void Player::UpdateWaterDamage()
{
	// 現在のステージから水位を取得する
	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	StageLoader* stageLoader = stage ? stage->GetComponent<StageLoader>() : nullptr;
	// 水面より0.4m下をダメージ判定に使用し、水位がなければ-0.3mを基準にする
	float waterDamageHeight = stageLoader ? stageLoader->Get_worldWaterHeight() - 0.4f : -0.3f;
	isInWater = transform.position.y < waterDamageHeight;

	// 水中の毒沼演出は死亡演出中に無効化する
	PostProcessController::Instance().SetPoisonVignette(!deathSequenceActive.get() && isInWater.get());

	if (deathSequenceActive.get())
	{
		UpdateDeathSequence();
		if (motor) motor->Set_externalVelocity(knockBackVelocity);
		return;
	}

	dodgeCooldownTimer.Update(Game::Time::unscaledDeltaTime);

	// 水中にいる間、一定間隔でダメージを与える
	if (isInWater.get())
	{
		if (damageLowerHeightTimer.Get_elapsed() > DamageLowerHeightDuration)
		{
			DamageData dmgData;
			dmgData.damage = damageWaterAmount.get();
			dmgData.hitPosition.reset();
			dmgData.targetCollider = nullptr;

			TakeDamage(dmgData);

			vmdl->Get_renderer()->PlaySoundSource("WATER_DAMAGE");

			damageLowerHeightTimer.Reset();
		}

		damageLowerHeightTimer.Advance();
	}
	else
	{
		damageLowerHeightTimer.Reset();
	}
}

void Player::UpdateHealth()
{
	if (IsDead() || life >= maxLife || IsInBattle())
	{
		healthRecoveryTimer.Reset();

		return;
	}

	const auto recoveryCount = healthRecoveryTimer.TickCount();

	for (std::size_t i = 0; i < recoveryCount && life < maxLife; ++i) Heal(healthRecoveryAmount.get());
}

void Player::OnHeal(float amount)
{
	vmdl->Get_renderer()->PlayParticleEmitter("HEAL");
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
	lockOnComponent->Set_active(false);

	CameraEffectController::Request(0.45f, 0.09f);
	TimeScaleController::Request(0.45f, 0.0f);
}

void Player::UpdateDeathSequence()
{
	deathSequenceTimer.Advance(Game::Time::unscaledDeltaTime);

	const float duration = std::max(deathVignetteDuration.get(), 0.001f);
	const float progress = std::clamp(deathSequenceTimer.Get_elapsed() / duration, 0.0f, 1.0f);
	constexpr float maximumVignetteProgress = 0.3f;
	PostProcessController::Instance().RequestDeathVignette(
		Easing::Evaluate(progress, Easing::Type::InSine) * maximumVignetteProgress);

	if (progress >= 1.0f && !deathReloadRequested.get())
	{
		deathReloadRequested = SceneManager::Instance().LoadScene<TestPlayScene>();
	}
}

// 足音・地形変形デバッグ

void Player::UpdateFootSound()
{
	if (!footSound) return;

	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	Terrain* terrain = stage ? stage->GetComponent<Terrain>() : nullptr;
	if (!terrain) return;

	const std::string layerName = terrain->GetSurfaceLayerName(transform.position);
	if (isInWater.get())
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

void Player::UpdateTerrainDeformInput()
{
	const bool deformKeyHeld = InputKit::InputSystem::IsFocusedWindow() && (GetAsyncKeyState('U') & 0x8000) != 0;
	if (deformKeyHeld && !terrainDeformKeyHeld.get())
	{
		Scene* scene = SceneManager::Instance().GetCurrentScene();
		Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
		Terrain* terrain = stage ? stage->GetComponent<Terrain>() : nullptr;
		if (terrain) terrain->Deform(transform.position, Vector3::Down, 5.0f);
	}

	terrainDeformKeyHeld = deformKeyHeld;
}
