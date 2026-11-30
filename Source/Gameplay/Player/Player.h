// Player.h
#pragma once

#include "Application/Time/Timer.h"
#include "Animation/Animator.h"

#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "Gameplay/Actor/Entity.h"

#include "Gameplay/Player/PlayerInput.h"
#include "Physics/Collider/CharacterController.h"
#include "Rendering/Component/VMDL.h"
#include "Rendering/Component/TrailRenderComponent.h"
#include "Animation/LookAt.h"

class ThirdPersonCameraController;
class CharacterMotorComponent;
class LockOnComponent;
class AfterimageComponent;
class Effect;
class VMDLColliderComponent;

class Player : public Entity
{
  public:
	Player();
	~Player() override;

	void OnUpdate() override;
	void OnLateUpdate() override;
	void OnDrawGUI() override;

	void OnDamaged(const DamageData& damageData) override;
	void OnDead(const DamageData& damageData) override;
	void OnHeal(float amount) override;
	void TakeDamage(const DamageData& damageData) override;
	bool IsDodgeInvincible() const { return dodgeInvincible; }
	bool IsJustDodging() const { return justDodgeTriggered; }
	float GetJustDodgeInputRemaining() const;
	bool CanContinueJustDodgeSkill() const;
	float GetJustDodgeSkillInputRemaining() const;
	bool IsJustDodgeSkillContinuationQueued() const { return anim && anim->GetBool("SkillContinue"); }
	bool IsUsingJustDodgeSkill() const { return justDodgeSkillActive; }
	bool IsSprinting() const { return sprinting; }
	// ワールド座標の方向へ回避する。forceでクールダウンを無視する（遷移可否はAnimatorで判定）。
	void QuickShift(const Vector3& direction, bool force = false);

	void OnTriggerEnter(PhysicsComponent* self, PhysicsComponent* other, const Vector3& point,
		const Vector3& normal) override;
	void OnTriggerExit(PhysicsComponent* self, PhysicsComponent* other, const Vector3& point,
		const Vector3& normal) override;

	PlayerInput* GetPlayerInput() const { return GetComponent<PlayerInput>(); }
	ThirdPersonCameraController* GetCameraController() const { return cameraController; }

	VMDLModel* GetModel() const { return model.get(); }

	void SetSpineAngleX(float angleX) { spineAngleX = angleX; }
	float GetSpinAngleX() const { return spineAngleX; }

	void SetFirstPerson(bool firstPerson) { isFirstPerson = firstPerson; }
	bool IsFirstPerson() const { return isFirstPerson; }

	void DeathOfFall() override;

	bool IsInBattle() const { return inBattleTimer.GetRemaining() > 0.0f; }

	// ThirdPersonCameraController をセットすることでカメラ基準移動が有効になる
	void SetCameraController(ThirdPersonCameraController* cam) { cameraController = cam; }
	void SetSpawnTransform(const Transform& spawnTransform);
	void FinishMovie();

	Vector3 GetHPGaugePosition() const;

	void SetTutorial(bool enabled) { isTutorial = enabled; }
	bool IsTutorial() const {return isTutorial;}

  private:
	enum class InputMode { Movement, Action, Dodge, Skill };

	void InitializeModel();
	void InitializeMovement();
	void RemapQuickshiftWindTracks(VMDLModel& model);
	void RegisterAnimationCallbacks();
	void UpdateAttackContacts();
	bool RegisterAttackContact(PhysicsComponent* attack, PhysicsComponent* other, Actor* target);
	void ResolveAttackHit(
		VMDLColliderComponent* attack, Actor* target, Vector3& hitPosition, Vector3& hitNormal);
	float GetAttackDamage(const Entity* target, bool skillAttack, bool kick) const;
	void HandleAttackContact(PhysicsComponent* self, PhysicsComponent* other, const Vector3& point,
		const Vector3& normal);
	void UpdateTerrainDeformInput();
	void UpdateDodgeState(InputMode mode);
	void SetDodgeInvincibility(bool enabled);
	Vector3 GetCameraRelativeDirection(float inputX, float inputZ) const;
	void UpdateMoveDirection(
		const InputContext& input, float inputLength, InputMode mode);
	void UpdateMovementAnimation(
		const InputContext& input, float inputLength, InputMode mode);
	Actor* GetJustDodgeTarget() const;
	void HandleAttackInput(const InputContext& input);
	void StartJustDodgeSkill(Actor* target);
	void ActivateJustDodgeSkill();

	struct AttackContact
	{
		std::weak_ptr<Actor> target;
		std::unordered_set<PhysicsComponent*> colliders;
	};
	std::unordered_map<PhysicsComponent*, std::unordered_map<Actor*, AttackContact>> attackContacts;
	void UpdateWaterDamage();
	void UpdateInput(InputMode mode);
	Vector3 GetDodgeInputDirection(const InputContext& input) const;
	void UpdateDodgeInputBuffer(const Vector3& direction);
	void UpdateLocomotionInput(const InputContext& input, float inputLength, InputMode mode, bool dodgePressed);
	void UpdateHealth();
	void UpdateDeathSequence();
	void UpdateFootSound();
	void UpdateBattleStatus();
	bool IsEnemyAttackActive(const Actor* enemy, const PhysicsComponent* collider) const;
	void TriggerJustDodge(Actor* attacker);
	void PlayAttackHitEffect(const Vector3& position);

  protected:
	void OnAwake() override;
	void OnUninit() override;
	std::shared_ptr<VMDLModel> model = nullptr;

	// 描画
	Animator* anim = nullptr;
	VMDL* vmdl = nullptr;

	bool isTutorial = false;

	ThirdPersonCameraController* cameraController = nullptr;
	bool isFirstPerson = false;
	float spineAngleX = 0.0f;
	TrailRenderComponent* trail = nullptr;
	AfterimageComponent* afterimage = nullptr;
	std::shared_ptr<Effect> attackHitEffect;
	bool dodgeInvincible = false;
	bool justDodgeTriggered = false;
	bool justDodgeWindowActive = false;
	Actor* justDodgeAttacker = nullptr;
	bool justDodgeSkillActive = false;
	std::weak_ptr<Actor> justDodgeSkillTarget;
	Game::Timer dodgeCooldownTimer{0.0f};
	float dodgeCooldownDuration = 0.05f;
	bool dodgeWasActive = false;
	Game::Timer dodgeInputBufferTimer{0.0f};
	const float dodgeInputBufferDuration = 0.2f;
	Vector3 bufferedDodgeDirection = Vector3::Zero;
	Game::Timer inBattleTimer{0.0f}; // バトル中(idleモーションが変わったり自動回復止まったりする)
	const float BattleTimerDuration = 10.0f;

	// 水に触れたらダメージ
	const float damageWaterAmount = 3.0f;
	Game::Timer damageLowerHeightTimer{2.0f};
	bool isInWater = false;

	// 移動
	CharacterController* cc = nullptr;
	CharacterMotorComponent* motor = nullptr;
	LockOnComponent* lockOnComponent = nullptr;
	float speed = 5.0f;
	bool sprinting = false;
	bool crouching = false;
	float crouchRootMotionScale = 0.75f;
	float waterMoveSpeedScale = 0.6f; // 水中の歩行・走行速度の倍率（1.0で通常速度）
	bool terrainDeformKeyHeld = false;
	Game::Timer healthRecoveryTimer{2.0f};
	float healthRecoveryAmount = 5.0f;
	bool deathSequenceActive = false;
	bool deathReloadRequested = false;
	Game::Timer deathSequenceTimer{0.0f};
	float deathVignetteDuration = 5.0f;

	// サウンド
	VMDLModel::VmdlSoundSource* footSound = nullptr;

	int hpGaugeNodeIndex = -1;
};