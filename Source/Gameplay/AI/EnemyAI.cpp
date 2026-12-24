#include "EnemyAI.h"

#include <ProfileKit/ProfileKit.h>

#include "Application/Time/GameTime.h"
#include "Gameplay/Actor/Actor.h"
#include "Gameplay/Camera/Camera.h"
#include "Gameplay/Scene/SceneManager.h"
#include "Gameplay/Stage/Stage.h"
#include "Physics/Core/PhysicsManager.h"
#include "Physics/Navigation/NavMeshAgent.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Component/VMDLModelComponent.h"

bool EnemyAI::showSightDebug = false;
bool EnemyAI::showStateLabel = true;

EnemyAI::EnemyAI(Object* owner, const std::string& path) : LuaScript(owner), initialScriptPath(path)
{
	// 索敵
	SetFloat("SearchRange", 15.0f);
	SetFloat("LostRange", 22.5f);

	// 視線
	SetFloat("SightRayLength", 16.5f);
	SetFloat("SightRayHeight", 0.05f);
	SetFloat("SightTargetHeight", 1.0f);
	SetFloat("SightHorizontalFov", 90.0f);
	SetFloat("SightVerticalFov", 60.0f);

	// ターゲット
	SetBool("HasTarget", false);
	SetBool("IsTargetInSearchRange", false);
	SetBool("IsTargetInLostRange", false);
	SetBool("IsTargetInSightAngle", false);
	SetBool("IsTargetVisible", false);
	SetBool("IsFacingTarget", false);
	SetFloat("TargetDistance", std::numeric_limits<float>::max());
	SetVector3("TargetPosition", Vector3::Zero);

	// 移動
	SetBool("HasDestination", false);
	SetBool("IsTurning", false);
	SetFloat("TurnAngle", 0.0f);
	SetFloat("TurnThreshold", 15.0f);
}

void EnemyAI::OnAwake()
{
	LuaScript::OnAwake();

	// 状態名は頭の上に出す
	if (const auto* renderer = owner->GetComponent<VMDLModelComponent>())
	{
		Vector3 center, size;
		if (const auto* model = renderer->Get_model(); model && model->GetLocalBounds(center, size))
			stateLabelOffset = center + Vector3(0.0f, size.y * 0.5f, 0.0f);
	}

	if (!HasScriptPath() && !initialScriptPath.empty()) Load(initialScriptPath);
}

void EnemyAI::OnStart()
{
	if (waitingForCamera) return;

	LuaScript::OnStart();
}

void EnemyAI::OnEnabled()
{
	if (waitingForCamera) return;

	CallScript("Start");
}

void EnemyAI::OnDisabled()
{
	CallScript("Stop");
	StopMovement();
}

void EnemyAI::OnUpdate()
{
	PROFILE_FUNCTION();

	// カメラに映ったら開始
	if (waitingForCamera)
	{
		StopMovement();
		if (!IsVisibleToCamera()) return;

		waitingForCamera = false;
		LuaScript::OnStart();
	}

	LuaScript::OnUpdate();
}

void EnemyAI::OnLateUpdate()
{
	PROFILE_FUNCTION();
	if (waitingForCamera) return;

	CallScript("LateUpdate");
}

void EnemyAI::WaitForCamera(const Vector3& centerOffset, float radius)
{
	cameraActivationCenter = centerOffset;
	cameraActivationRadius = std::max(radius, 0.0f);
	waitingForCamera = true;
}

bool EnemyAI::IsVisibleToCamera() const
{
	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	Camera* camera = stage ? stage->GetActiveCamera() : nullptr;

	return camera && camera->IsVisible(*owner, cameraActivationCenter, cameraActivationRadius);
}

void EnemyAI::AddAction(const std::string& name, Action enter, Action update, Action late, Action exit)
{
	actions[name] = {std::move(enter), std::move(update), std::move(late), std::move(exit)};
}

bool EnemyAI::GetBool(const std::string& name, bool fallback) const
{
	const auto found = bools.find(name);
	return found != bools.end() ? found->second : fallback;
}

float EnemyAI::GetFloat(const std::string& name, float fallback) const
{
	const auto found = floats.find(name);
	return found != floats.end() ? found->second : fallback;
}

void EnemyAI::SetSearchRange(float value)
{
	const float searchRange = std::max(value, 0.0f);
	SetFloat("SearchRange", searchRange);
	if (GetFloat("LostRange", searchRange) < searchRange) SetFloat("LostRange", searchRange);
}

void EnemyAI::Set_lostRange(float value)
{
	SetFloat("LostRange", std::max(value, GetFloat("SearchRange", 20.0f)));
}

void EnemyAI::LockOn(Actor* actor)
{
	if (!actor || actor == owner) return;

	lockedTarget = actor;
	target = actor;
}

void EnemyAI::SetMovementLocked(bool value)
{
	// 固定する瞬間だけターゲットを向く
	if (value && !movementLocked) FaceTarget();
	movementLocked = value;
	if (movementLocked) StopMovement();
}

void EnemyAI::MoveToTarget(float speed)
{
	if (movementLocked || !target || !GetBool("IsTargetInLostRange"))
	{
		StopMovement();
		return;
	}

	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();
	if (navMeshAgent)
	{
		navMeshAgent->Set_speed(speed);
		navMeshAgent->MoveToTarget(target);
	}

	FaceTarget();
}

void EnemyAI::StopMovement()
{
	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();
	if (navMeshAgent) navMeshAgent->Stop();
}

void EnemyAI::FaceTarget()
{
	auto* actor = dynamic_cast<Actor*>(owner);
	if (!actor || !target || GetBool("RotationPaused")) return;

	Vector3 direction = target->transform.position - actor->transform.position;
	direction.y = 0.0f;
	if (direction.LengthSquared() <= eps) return;

	const Quaternion currentRotation = actor->transform.rotation;
	const Quaternion targetRotation =
		Quaternion::CreateFromYawPitchRoll(atan2f(direction.x, direction.z), 0.0f, 0.0f);

	const float deltaTime = Game::Time::deltaTime;
	const float angularSpeed = GetFloat("TurnAngularSpeed");
	const float dot = fabsf(currentRotation.Dot(targetRotation));
	const float angle = 2.0f * acosf(std::clamp(dot, 0.0f, 1.0f));

	// 角速度の指定があれば一定速度、なければ補間
	const float turnAmount = angularSpeed > 0.0f
								 ? std::min(1.0f, RAD(angularSpeed) * deltaTime / std::max(angle, eps))
								 : 1.0f - expf(-trackingTurnSpeed * deltaTime);

	actor->transform.SetRotation(Quaternion::Slerp(currentRotation, targetRotation, turnAmount));
}

void EnemyAI::UpdateSensors()
{
	PROFILE_FUNCTION();
	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();

	const float searchRange = GetFloat("SearchRange", 20.0f);
	const float lostRange = std::max(GetFloat("LostRange", searchRange * 1.5f), searchRange);
	const float distance = UpdateTarget(dynamic_cast<Actor*>(owner), searchRange, lostRange);
	const bool hasTarget = target;

	SetBool("HasTarget", hasTarget);
	SetBool("IsTargetInSearchRange", hasTarget && distance <= searchRange);
	SetBool("IsTargetInLostRange", hasTarget && distance <= lostRange);
	SetFloat("TargetDistance", distance);
	SetVector3("TargetPosition", hasTarget ? target->transform.position : Vector3::Zero);

	UpdateTurnSensors(hasTarget);
	UpdateSight();

	// 固定ターゲットは常に見えている扱い
	if (target && target == lockedTarget)
	{
		SetBool("IsTargetInSightAngle", true);
		SetBool("IsTargetVisible", true);
	}
}

// ターゲットまでの距離を返す
float EnemyAI::UpdateTarget(Actor* ownerActor, float searchRange, float lostRange)
{
	PROFILE_FUNCTION();

	if (!ownerActor)
	{
		target = nullptr;
		lockedTarget = nullptr;
		return std::numeric_limits<float>::max();
	}

	const Vector3 ownerPosition = ownerActor->transform.position;

	// 今の相手が追跡範囲内なら維持(消えた相手を触らないように一覧から探す)
	for (Actor* actor : Actor::FindAll())
	{
		if (!actor || actor != target) continue;
		if (actor->IsPendingDestroy() || !actor->Is_active()) break;

		const float distance = Vector3::Distance(actor->transform.position, ownerPosition);
		if (distance <= lostRange) return distance;
		break;
	}

	if (lockedTarget == target) lockedTarget = nullptr;
	target = nullptr;

	// 一番近い相手を探す
	float closestDistance = std::numeric_limits<float>::max();
	for (Actor* actor : Actor::FindAll())
	{
		if (!actor || actor == ownerActor) continue;
		if (actor->IsPendingDestroy() || !actor->Is_active()) continue;
		if (!actor->CompareTag(targetTag)) continue;

		const float distance = Vector3::Distance(actor->transform.position, ownerPosition);
		if (distance > searchRange || distance >= closestDistance) continue;

		closestDistance = distance;
		target = actor;
	}

	return closestDistance;
}

void EnemyAI::RefreshMovementSensors()
{
	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();
	UpdateTurnSensors(target != nullptr);
}

void EnemyAI::UpdateTurnSensors(bool hasTarget)
{
	const bool hasDestination = navMeshAgent && navMeshAgent->HasDestination();
	const bool manualMovement = navMeshAgent && navMeshAgent->Is_manualUpdate();

	// 0も正しい角度なので目的地への角度に置き換えない
	const float turnAngle = hasDestination || manualMovement ? navMeshAgent->Get_currentTurnAngle() : 0.0f;
	const float turnThreshold = RAD(std::max(GetFloat("TurnThreshold", 15.0f), 0.0f));
	const bool turning =
		manualMovement ? navMeshAgent->Is_turning() : hasDestination && fabsf(turnAngle) > turnThreshold;

	// ターゲットとの角度
	float targetAngle = 0.0f;
	auto* actor = dynamic_cast<Actor*>(owner);
	if (actor && hasTarget && target)
	{
		Vector3 toTarget = target->transform.position - actor->transform.position;
		toTarget.y = 0.0f;
		if (toTarget.LengthSquared() > eps)
			targetAngle = atan2f(toTarget.Dot(actor->transform.GetRight()), toTarget.Dot(actor->transform.GetForward()));
	}

	SetBool("HasDestination", hasDestination);
	SetBool("IsTurning", turning);
	SetBool("IsFacingTarget", hasTarget && fabsf(targetAngle) <= turnThreshold);
	SetFloat("TargetTurnAngle", DEG(targetAngle));
	SetFloat("TurnAngle", DEG(turnAngle));
}

Sight::Settings EnemyAI::GetSightSettings() const
{
	Sight::Settings settings;
	settings.length = GetFloat("SightRayLength", settings.length);
	settings.height = GetFloat("SightRayHeight", settings.height);
	settings.targetHeight = GetFloat("SightTargetHeight", settings.targetHeight);
	settings.horizontalFov = GetFloat("SightHorizontalFov", settings.horizontalFov);
	settings.verticalFov = GetFloat("SightVerticalFov", settings.verticalFov);

	return settings;
}

void EnemyAI::UpdateSight()
{
	PROFILE_FUNCTION();

	const auto* actor = dynamic_cast<const Actor*>(owner);
	if (actor) sight = Sight::Check(*actor, target, GetSightSettings());

	SetBool("IsTargetInSightAngle", actor && sight.inAngle);
	SetBool("IsTargetVisible", actor && sight.visible);
}

void EnemyAI::BindEnvironment(sol::environment& environment)
{
	environment["GetBool"] = [this](const std::string& name) { return GetBool(name); };
	environment["GetFloat"] = [this](const std::string& name) { return GetFloat(name); };
	environment["SetBool"] = [this](const std::string& name, bool value) { SetBool(name, value); };
	environment["SetFloat"] = [this](const std::string& name, float value) { SetFloat(name, value); };
	environment["SetState"] = [this](const std::string& name) { stateName = name; };

	// phaseは1から(enter, update, late, exit)
	environment["Action"] = [this](const std::string& name, int phase) {
		const auto found = actions.find(name);
		if (found == actions.end() || phase < 1 || phase > 4) return;

		const auto& action = found->second[phase - 1];
		if (action) action();
	};

	environment["GetVector3"] = [this, environmentState = environment.lua_state()](const std::string& name) {
		const auto found = vectors.find(name);
		const Vector3 value = found != vectors.end() ? found->second : Vector3::Zero;
		sol::state_view state(environmentState);

		return state.create_table_with("x", value.x, "y", value.y, "z", value.z);
	};

	environment["GetTargetsInSearchRange"] = [this, environmentState = environment.lua_state()]() {
		sol::state_view state(environmentState);
		sol::table result = state.create_table();

		const auto* ownerActor = dynamic_cast<const Actor*>(owner);
		if (!ownerActor) return result;

		int index = 1;
		for (Actor* actor : Actor::FindAllByTag(targetTag))
		{
			if (!actor || actor == owner || actor->IsPendingDestroy() || !actor->Is_active()) continue;

			const Vector3 position = actor->transform.position;
			const float distance = Vector3::Distance(position, ownerActor->transform.position);
			if (distance > GetFloat("SearchRange")) continue;

			result[index++] = state.create_table_with("name", actor->Get_name(), "distance", distance, "position",
				state.create_table_with("x", position.x, "y", position.y, "z", position.z));
		}

		return result;
	};

	environment["SetTrackingTurnSpeed"] = [this](float speed) { Set_trackingTurnSpeed(speed); };
	environment["MoveToTarget"] = [this](float speed) { MoveToTarget(speed); };
	environment["StopMovement"] = [this]() { StopMovement(); };
	environment["FaceTarget"] = [this]() { FaceTarget(); };
}

void EnemyAI::OnRender(const RenderContext& rc)
{
	if (!showDebug) return;

	DrawStateLabel(rc);
	if (showSightDebug) DrawSightDebug();
}

// vstg editorから持ってきた
void EnemyAI::DrawStateLabel(const RenderContext& rc) const
{
	const auto* actor = dynamic_cast<const Actor*>(owner);
	if (!showStateLabel || stateName.empty() || !rc.camera || !actor) return;

	const Vector3 anchor = Vector3::Transform(stateLabelOffset, actor->transform.GetMatrix());
	const Vector2 viewportSize(Game::Graphics::ScreenWidth, Game::Graphics::ScreenHeight);
	Vector2 screenPosition;
	if (!WorldToScreen(anchor, rc.camera->GetView() * rc.camera->Get_projection(), viewportSize, screenPosition))
		return;

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const ImVec2 textSize = ImGui::CalcTextSize(stateName.c_str());
	const ImVec2 position(viewport->Pos.x + screenPosition.x - textSize.x * 0.5f,
		viewport->Pos.y + screenPosition.y - textSize.y - 12.0f);

	ImDrawList* drawList = ImGui::GetBackgroundDrawList(const_cast<ImGuiViewport*>(viewport));
	drawList->AddRectFilled({position.x - 5.0f, position.y - 3.0f},
		{position.x + textSize.x + 5.0f, position.y + textSize.y + 3.0f}, IM_COL32(0, 0, 0, 170), 4.0f);
	drawList->AddText(position, IM_COL32(255, 255, 255, 255), stateName.c_str());
}

void EnemyAI::DrawSightDebug() const
{
	const auto* actor = dynamic_cast<const Actor*>(owner);
	if (!actor) return;

	// 索敵範囲と追跡範囲
	auto* shapeRenderer = Game::Graphics::Instance().GetShapeRenderer();
	const float searchRange = GetFloat("SearchRange", 20.0f);
	const float lostRange = std::max(GetFloat("LostRange", searchRange * 1.5f), searchRange);
	if (searchRange > 0.0f)
		shapeRenderer->DrawSphere(actor->transform.position, searchRange, Color(1.0f, 1.0f, 1.0f, 1.0f));
	if (lostRange > searchRange)
		shapeRenderer->DrawSphere(actor->transform.position, lostRange, Color(1.0f, 0.65f, 0.15f, 1.0f));

	Sight::DrawDebug(*actor, GetSightSettings(), sight);
}
