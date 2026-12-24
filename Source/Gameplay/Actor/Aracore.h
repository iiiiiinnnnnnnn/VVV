#pragma once

#include <ImBynder/ImBynder.h>

#include "Core/Foundation/Property.h"

#include "Entity.h"
#include "Application/Time/Clock.h"

class Animator;
class BossBarWidget;
class Effect;
class CharacterController;
class EnemyAI;
class MultiLegFootIK;
class NavMeshAgent;
class Player;
class StageLoader;
class Terrain;
class VMDL;
class VMDLModel;
class HitstopVibrationComponent;
class AfterimageComponent;

// Luaが選んだ移動を、移動・旋回アニメーションと物理移動へ反映する
// 行動の選択や攻撃タイミングは担当しない
class AracoreAINavigation
{
public:
	void Initialize(EnemyAI* ai, NavMeshAgent* agent, Animator* animator, MultiLegFootIK* feet);

	void Walk(float speed)
	{
		Request(Movement::Walk, speed);
	}
	void Chase(float speed)
	{
		Request(Movement::Chase, speed);
	}
	void TurnInPlace()
	{
		Request(Movement::TurnInPlace, 0.0f);
	}
	void Tossin(float speed)
	{
		Request(Movement::Tossin, speed);
	}
	void Stop();
	void Update();

private:
	enum class Movement
	{
		Stopped,
		Walk,
		Chase,
		TurnInPlace,
		Tossin
	};

	void Request(Movement movement, float speed);
	void UpdateTurnDirection(float angle);
	bool IsAnimationReady() const;

	EnemyAI* controller = nullptr;
	NavMeshAgent* agent = nullptr;
	Animator* animator = nullptr;
	MultiLegFootIK* feet = nullptr;

	Movement movement = Movement::Stopped;
	float speed = 0.0f;
	int turningDirection = 0;
};

class Aracore : public Entity
{
public:
	Aracore(Player* player, const Transform& transform, Terrain* terrain = nullptr,
		const std::string& modelPath = "Aracore");
	~Aracore() override;

	void OnUpdate() override;
	void OnLateUpdate() override;
	void OnDrawGUI() override;

	void OnCollisionEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;
	void OnTriggerEnter(
		PhysicsComponent* self, PhysicsComponent* other, const Vector3& point, const Vector3& normal) override;

	bool IsDead() const override
	{
		return movieDefeated;
	}

	IS(defeatMovieRequested)
	void ClearDefeatMovieRequest()
	{
		defeatMovieRequested = false;
	}
	void RequestDefeatMovie();
	void CompleteDefeatMovie();
	void TakeDamage(const DamageData& damageData) override;
	void OnDamaged(const DamageData& damageData) override;
	void OnDead(const DamageData& damageData) override;

	IS(chasingPlayer)
	bool HasDetectedPlayer() const
	{
		return playerDetected;
	}
	bool IsThreating() const
	{
		return phase.Is_threatActive();
	}
	void SetBossBar(BossBarWidget* value);

	GETTER(battleTime)

private:
	// ジャンプの移動・アニメーション待機・着地後の処理
	  class JumpState
	  {
	public:
		  void Begin(const Vector3& start, const Vector3& landing)
		  {
			  startPosition = start;
			  landingPosition = landing;
			  landed = false;
			  waitingForLanding = true;
			  deformPending = false;
			  animationPending = true;
		  }

		  void Landed()
		  {
			  landed = true;
			  waitingForLanding = false;
		  }

		  IS(landed)
		IS(waitingForLanding)
		IS(animationPending)
			  IS(deformPending)
			  GETTER(startPosition)
			GETTER(landingPosition)

	private:
		  Vector3 startPosition = Vector3::Zero;
		  Vector3 landingPosition = Vector3::Zero;
		  bool landed = false;
		  bool animationPending = false;
		  bool waitingForLanding = false;
		  bool deformPending = false;

	public:
			SETTER(waitingForLanding)
			SETTER(animationPending)
			SETTER(deformPending)
	  };

	// 形態変化の開始、Threat再生の確認、演出時間をひとまとまりに扱う
	class PhaseState
	{
	public:
		void Begin()
		{
			angry = true;
			threatActive = true;
			waitingForAnimation = true;
			elapsed.Reset();
		}

		void AnimationStarted()
		{
			waitingForAnimation = false;
			elapsed.Reset();
		}

		void Advance(float deltaTime)
		{
			if (angry && !waitingForAnimation && threatActive) elapsed.Advance(deltaTime);
		}

		void EndThreat()
		{
			threatActive = false;
		}
		void CancelPresentation()
		{
			waitingForAnimation = false;
			threatActive = false;
		}

		IS(angry)
		IS(threatActive)
		IS(waitingForAnimation)
			float GetElapsedTime() const
		{
			return elapsed.Get_elapsed();
		}

	private:
		bool angry = false;
		bool threatActive = false;
		bool waitingForAnimation = false;
		Stopwatch elapsed;
	};

	// Animatorが要求を受理するまで保持する優先順位は被ダメージ→ジャンプ→威嚇
	class ReactionState
	{
	public:
		void RequestDamage()
		{
			Set_damagePending(true);
		}
		void RequestThreat()
		{
			Set_threatPending(true);
		}
		IS(damagePending)
		IS(threatPending)
		GETTER(lastThreatTarget)

		void ClearPending()
		{
			damagePending = false;
			threatPending = false;
		}

	private:
		bool damagePending = false;
		bool threatPending = false;
		Actor* lastThreatTarget = nullptr;

	public:
		SETTER(damagePending)
		SETTER(threatPending)
		SETTER(lastThreatTarget)
	};

	// 帰還ジャンプと死亡アニメーションは同時に進めない
	class DeathState
	{
	public:
		void Begin(const Vector3& start, const Vector3& landing)
		{
			stage = Stage::Returning;
			elapsed.Reset();
			startPosition = start;
			landingPosition = landing;
		}

		void Landed()
		{
			stage = Stage::Animation;
		}

		void Advance(float deltaTime)
		{
			elapsed.Advance(deltaTime);
		}

		bool IsReturning() const
		{
			return stage == Stage::Returning;
		}

		bool IsAnimationPlaying() const
		{
			return stage == Stage::Animation;
		}

		float GetElapsedTime() const
		{
			return elapsed.Get_elapsed();
		}

		GETTER(startPosition)
		GETTER(landingPosition)
		GETTER(duration)
		GETTER(height)

	private:
		enum class Stage
		{
			Inactive,
			Returning,
			Animation
		};

		Stage stage = Stage::Inactive;
		Vector3 startPosition = Vector3::Zero;
		Vector3 landingPosition = Vector3::Zero;
		Stopwatch elapsed;
		float duration = 1.8f;
		float height = 9.0f;
	};

	IntervalTimer healTime{10.0f};

	// 初期化とLuaへの行動登録
	void OnAwake() override;
	void OnUninit() override;
	void ConfigureAI();
	void RegisterAIActions();

	// Luaから呼ばれる行動開始・更新・終了を同じ順に並べる
	void StopAIAction();
	void BeginFreedomWait();
	void BeginWander();
	void UpdateWanderTurn();
	void EndWanderTurn();
	void BeginThreat();
	void BeginChase();
	void UpdateChase();
	void BeginTossinTurn();
	void UpdateTossinTurn();
	void BeginTossin();
	void UpdateTossin();
	void BeginRecovery();
	void BeginJump();
	void UpdateJump();
	void EndJump();
	void BeginPhaseThreat();
	void UpdatePhaseThreat();
	void EndPhaseThreat();

	// アニメーション要求の再送と、ジャンプの着地待ち
	void PlayThreatPresentation();
	void UpdateThreatPresentation();
	void UpdateReactionAnimation();
	void UpdateJumpAnimationLandingHold();
	void UpdateAnimatedModelTransform();

	// 形態変化・体力表示・着地演出
	void UpdateHealthPresentation();
	void UpdateHealthDissolve(float deltaTime);
	void UpdateAngryColor();
	void DeformTerrainAtLanding();
	void SpawnDeerFromSky();
	void ShakeCameraAtLanding();
	void UpdateDeathSequence();

	// 接触・追跡BGM・HUD
	void UpdateChaseState();
	void SetPlayerDetected(bool detected);

	// コンポーネントの所有権はEntity側にある
	std::string modelPath;
	Animator* anim = nullptr;
	VMDL* vmdl = nullptr;
	std::shared_ptr<VMDLModel> model;
	CharacterController* characterController = nullptr;
	NavMeshAgent* navMeshAgent = nullptr;
	MultiLegFootIK* multiLegFootIK = nullptr;
	EnemyAI* controller = nullptr;
	HitstopVibrationComponent* hitstopVibration = nullptr;
	AfterimageComponent* afterImage = nullptr;

	AracoreAINavigation navigation;
	JumpState jump;
	bool movieDefeated = false;
	bool defeatMovieRequested = false;
	PhaseState phase;
	ReactionState reaction;
	DeathState death;
	bool chasingPlayer = false;

	ImGui::bynder_float battleTime{this, "アラコア/状態/バトル時間", 0.0f, false, ImGui::FlagType::seconds};
	bool endedMovie = false;

	ImGui::bynder_float deformPower{this, "アラコア/調整/地形の凹みの強さ", 2.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float deformRadius{this, "アラコア/調整/地形の凹みの半径", 7.0f, true, ImGui::FlagType::standard};

	// インスペクタ
	ImGui::bynder_text aiText{this, "AI", [] { return "Resources/AI/Aracore.lua"; }};
	ImGui::bynder_custom footColliderList{this, "足の当たり判定", [this] {
		for (Vector3& position : colPositions)
		{
			ImGui::PushID(&position);
			ImGuiToolKit::DragPosFloat3("足の当たり判定の位置", &position.x, 0.01f);
			ImGui::PopID();
		}
	}};

	// インスペクタのボタン
	ImGui::bynder_button threatButton{this, "アラコア/操作/威嚇", [this] { PlayThreatPresentation(); }};
	ImGui::bynder_button damageButton{this, "アラコア/操作/20ダメージ", [this] { TakeDamage(DamageData{.damage = 20.0f}); }};
	ImGui::bynder_button killButton{this, "アラコア/操作/キル", [this] { TakeDamage(DamageData{.damage = 10000.0f}); }};

	// シーン側から渡される参照と、ボス全体の情報
	Player* player = nullptr;
	Terrain* terrain = nullptr;
	StageLoader* stageLoader = nullptr;
	BossBarWidget* bossBar = nullptr;
	Vector3 spawnPosition = Vector3::Zero;
	bool playerDetected = false;
	float healthDissolveAmount = 0.0f;
	std::vector<Vector3> colPositions;

	ImGui::bynder_float decalSize{this, "アラコア/調整/デカールの大きさ", 17.0f, true, ImGui::FlagType::standard};

public:
	SETTER(stageLoader)
};
