#pragma once

#include <ImBynder/ImBynder.h>

#include "Application/Time/Clock.h"
#include "Animation/Animator.h"
#include "Animation/LookAt.h"
#include "Gameplay/Actor/Entity.h"
#include "Physics/Collider/CharacterController.h"
#include "Rendering/Component/VMDL.h"
#include "Rendering/Component/TrailRenderComponent.h"
#include "PlayerInput.h"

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

	void OnHeal(float amount) override;
	void OnDamaged(const DamageData& damageData) override;
	void OnDead(const DamageData& damageData) override;
	void TakeDamage(const DamageData& damageData) override;
	void DeathOfFall() override;

	void OnTriggerEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;
	void OnTriggerExit(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;

	// キャラクターコントローラーの初期設定
	ImGui::bynder_float ccRadius{this, "キャラの当たり判定/半径", 0.25f, false, ImGui::FlagType::standard};
	ImGui::bynder_float ccTotalHeight{this, "キャラの当たり判定/全高", 1.7f, false, ImGui::FlagType::standard};
	ImGui::bynder_float ccStepOffset{this, "キャラの当たり判定/段差許容高さ", 0.15f, false, ImGui::FlagType::standard};
	ImGui::bynder_float ccSlopeLimitDeg{this, "キャラの当たり判定/登坂角度", 70.0f, false, ImGui::FlagType::degrees};
	ImGui::bynder_float ccContactOffset{this, "キャラの当たり判定/接触オフセット", 0.05f, false, ImGui::FlagType::standard};

	// 役職・武器
	enum class Role
	{
		Null,
		Sword,
		Axe
	};

	ImGui::bynder_ptr<Role> role{this, "状態/役職/現在", Role::Sword, false, ImGui::FlagType::standard};
	ImGui::bynder_ptr<Role> prevRole{this, "状態/役職/前回", Role::Sword, false, ImGui::FlagType::standard};

	GETTER(role)
	void UpdateRole();

	// 外部からの操作
	void SetSpawnTransform(const Transform& spawnTransform);
	void FinishMovie();

	// ワールド座標の方向へ回避する、forceでクールダウンを無視する
	void QuickShift(const Vector3& direction, bool force = false);

	// コンポーネント・描画情報
	PlayerInput* GetPlayerInput() const
	{
		return GetComponent<PlayerInput>();
	}
	VMDLModel* Get_model() const
	{
		return model.get();
	}
	Vector3 GetHPGaugePosition() const;

	// タイマーやAnimatorから計算する状態
	bool IsInBattle() const
	{
		return inBattleTimer.Get_remaining() > 0.0f;
	}
	float GetJustDodgeInputRemaining() const;
	bool CanContinueJustDodgeSkill() const;
	float GetJustDodgeSkillInputRemaining() const;
	bool IsJustDodgeSkillContinuationQueued() const
	{
		return anim && anim->GetBool("SkillContinue");
	}

	// チュートリアル状態はシーン側が制御するため、GUIでは閲覧のみ
	PROPERTY(
		ImGui::bynder_bool, tutorial, SETTER, IS, ImGui::bynder_bool(this, "状態/チュートリアル", false, false, ImGui::FlagType::yesno))

protected:
	void OnAwake() override;
	void OnUninit() override;

	// モデル・描画・アニメーション
	std::shared_ptr<VMDLModel> model = nullptr;
	VMDL* vmdl = nullptr;
	Animator* anim = nullptr;
	TrailRenderComponent* trail = nullptr;
	AfterimageComponent* afterimage = nullptr;
	std::shared_ptr<Effect> attackHitEffect;
	int hpGaugeNodeIndex = -1;

	// カメラ
	ThirdPersonCameraController* cameraController = nullptr;
	ImGui::bynder_bool isFirstPerson{this, "状態/カメラ/一人称", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_float spineAngleX{this, "状態/カメラ/上半身角度", 0.0f, false, ImGui::FlagType::standard};

	// 移動・ロックオン
	CharacterController* cc = nullptr;
	CharacterMotorComponent* motor = nullptr;
	LockOnComponent* lockOnComponent = nullptr;
	float speed = 5.0f; // 現行Player.cppでは未使用

	ImGui::bynder_float crouchRootMotionScale{this, "調整/移動/しゃがみ移動倍率", 0.75f, true, ImGui::FlagType::_1_percent};
	ImGui::bynder_float waterMoveSpeedScale{this, "調整/移動/水中移動倍率", 0.6f, true, ImGui::FlagType::_1_percent};

	ImGui::bynder_bool sprinting{this, "状態/移動/走り中", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_bool crouching{this, "状態/移動/しゃがみ中", false, false, ImGui::FlagType::yesno};

	// 回避・ジャスト回避
	ImGui::bynder_float dodgeCooldownDuration{this, "調整/回避/クールダウン時間", 0.05f, true, ImGui::FlagType::seconds};
	Countdown dodgeCooldownTimer{0.0f};

	ImGui::bynder_bool dodgeInvincible{this, "状態/回避/無敵中", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_bool justDodgeTriggered{this, "状態/回避/ジャスト回避", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_bool justDodgeSkillActive{this, "状態/回避/ジャスト回避スキル使用中", false, false, ImGui::FlagType::yesno};

	ImGui::bynder_bool justDodgeWindowActive{this, "状態/回避/ジャスト回避受付中", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_bool dodgeWasActive{this, "状態/回避/回避入力処理中", false, false, ImGui::FlagType::yesno};
	Actor* justDodgeAttacker = nullptr;
	std::weak_ptr<Actor> justDodgeSkillTarget;

	// 先行入力
	ImGui::bynder_float savedInputDuration{this, "調整/先行入力/受付時間", 0.25f, true, ImGui::FlagType::seconds};
	ImGui::bynder_vector3 savedInputDodgeDirection{this, "状態/先行入力/回避方向", Vector3::Zero, false, ImGui::FlagType::standard};
	Countdown savedInputDodgeTimer{0.0f};
	Countdown savedInputAttackTimer{0.0f};

	// 戦闘状態
	ImGui::bynder_float BattleTimerDuration{this, "調整/戦闘/戦闘状態の継続時間", 10.0f, true, ImGui::FlagType::_1_seconds};
	Countdown inBattleTimer{0.0f};

	// 水中ダメージ
	ImGui::bynder_float damageWaterAmount{this, "調整/水中/ダメージ量", 3.0f, true, ImGui::FlagType::standard};
	static constexpr float DamageLowerHeightDuration = 2.0f;
	Stopwatch damageLowerHeightTimer;
	ImGui::bynder_bool isInWater{this, "状態/移動/水中", false, false, ImGui::FlagType::yesno};

	// 非戦闘時の自然回復
	ImGui::bynder_float healthRecoveryAmount{this, "調整/回復/回復量", 5.0f, true, ImGui::FlagType::standard};
	IntervalTimer healthRecoveryTimer{2.0f};

	// 死亡演出・シーン再読み込み
	ImGui::bynder_float deathVignetteDuration{this, "調整/死亡演出/継続時間", 5.0f, true, ImGui::FlagType::_1_seconds};
	Stopwatch deathSequenceTimer;
	ImGui::bynder_bool deathSequenceActive{this, "状態/死亡/死亡シーケンス中", false, false, ImGui::FlagType::yesno};
	ImGui::bynder_bool deathReloadRequested{this, "状態/死亡/再読み込み要求済み", false, false, ImGui::FlagType::yesno};

	// 足音・地形変形デバッグ
	VMDLModel::VmdlSoundSource* footSound = nullptr;
	ImGui::bynder_bool terrainDeformKeyHeld{this, "状態/地形/変形キー押下中", false, false, ImGui::FlagType::yesno};

public:
	// アクセサ
	GETTER(cameraController)
	IS(isFirstPerson)
	GETTER(spineAngleX)
	IS(dodgeInvincible)
	IS(justDodgeTriggered)
	IS(justDodgeSkillActive)
	IS(sprinting)

private:
	enum class InputMode
	{
		Movement,
		Action,
		Dodge,
		Skill
	};

	// 同じ攻撃コライダーと対象の接触中はダメージを重複させない
	struct AttackContact
	{
		std::weak_ptr<Actor> target;
		std::unordered_set<PhysicsComponent*> colliders;
	};
	std::unordered_map<PhysicsComponent*, std::unordered_map<Actor*, AttackContact>> attackContacts;

	// 入力・移動
	void UpdateInput(InputMode mode);
	Vector3 GetCameraRelativeDirection(float inputX, float inputZ) const;
	void UpdateMoveDirection(const InputContext& input, float inputLength, InputMode mode);
	void UpdateMovementAnimation(const InputContext& input, float inputLength, InputMode mode);
	void UpdateLocomotionInput(const InputContext& input, float inputLength, InputMode mode, bool dodgePressed);
	void HandleAttackInput(const InputContext& input);

	// 先行入力
	void UpdateSavedInputDodge(const Vector3& direction);

	// 回避・ジャスト回避
	void UpdateDodgeState(InputMode mode);
	Vector3 GetDodgeInputDirection(const InputContext& input) const;
	Actor* GetJustDodgeTarget() const;
	void TriggerJustDodge(Actor* attacker);
	void StartJustDodgeSkill(Actor* target);
	void ActivateJustDodgeSkill();

	// 攻撃判定・戦闘
	void UpdateAttackContacts();
	bool RegisterAttackContact(PhysicsComponent* attack, PhysicsComponent* other, Actor* target);
	void ResolveAttackHit(VMDLColliderComponent* attack, Actor* target, Vector3& hitPosition, Vector3& hitNormal);
	float GetAttackDamage(const Entity* target, bool skillAttack, bool kick) const;
	void HandleAttackContact(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal);
	bool IsEnemyAttackActive(const Actor* enemy, const PhysicsComponent* collider) const;
	void PlayAttackHitEffect(const Vector3& position);
	void UpdateBattleStatus();

	// 水中・回復・死亡演出
	void UpdateWaterDamage();
	void UpdateHealth();
	void UpdateDeathSequence();

	// 足音・地形変形デバッグ
	void UpdateFootSound();
	void UpdateTerrainDeformInput();

public:
	SETTER(role)
	SETTER(cameraController)
	SETTER(isFirstPerson)
	SETTER(spineAngleX)

private:
	// インスペクタ
	ImGui::bynder_button swordButton{this, "役職を 剣士 に変更", [this] { Set_role(Role::Sword); }};
	ImGui::bynder_button axeButton{this, "役職を 斧使い に変更", [this] { Set_role(Role::Axe); }};
};
