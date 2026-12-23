#include "EnemyAI.h"
#include "Gameplay/Stage/Stage.h"

#include <ProfileKit/ProfileKit.h>

#include "Application/Time/GameTime.h"
#include "Gameplay/Actor/Actor.h"
#include "Gameplay/Camera/Camera.h"
#include "Gameplay/Scene/SceneManager.h"
#include "Physics/Core/PhysicsManager.h"
#include "Physics/Navigation/NavMeshActor.h"
#include "Physics/Navigation/NavMeshAgent.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Component/VMDLModelComponent.h"

bool EnemyAI::showSightDebug = false;
bool EnemyAI::showStateLabel = true;

EnemyAI::EnemyAI(Object* owner, const std::string& path) : LuaScript(owner), initialScriptPath(path)
{
	SetFloat("SearchRange", 15.0f);			 // 追跡開始距離
	SetFloat("LostRange", 22.5f);			 // 追跡終了距離
	SetFloat("SightRayLength", 16.5f);		 // 視線判定の長さ
	SetFloat("SightRayHeight", 0.05f);		 // 視線判定の高さ
	SetFloat("SightTargetHeight", 1.0f);	 // 視線判定のターゲットの高さ
	SetFloat("SightHorizontalFov", 90.0f);	 // 視線判定の水平視野角
	SetFloat("SightVerticalFov", 60.0f);	 // 視線判定の垂直視野角
	SetBool("HasTarget", false);			 // ターゲットしているかどうか
	SetBool("IsTargetInSearchRange", false); // ターゲットが追跡開始距離内にいるかどうか
	SetBool("IsTargetInLostRange", false);	 // ターゲットが追跡終了距離内にいるかどうか
	SetBool("IsTargetInSightAngle", false);	 // ターゲットが視線判定の角度内にいるかどうか
	SetBool(
		"IsTargetVisible", false); // ターゲットが視線判定の角度内にいて、かつ視線判定の障害物に遮られていないかどうか
	SetBool("HasDestination", false);							   // ナビメッシュの目的地が設定されているかどうか
	SetBool("IsTurning", false);								   // ナビメッシュの目的地に向かって回転中かどうか
	SetBool("IsFacingTarget", false);							   // ターゲットの方向を向いているかどうか
	SetFloat("TurnAngle", 0.0f);								   // ナビメッシュの目的地に向かって回転中の角度
	SetFloat("TurnThreshold", 15.0f);							   // ナビメッシュの目的地に向かって回転中の角度の閾値
	SetFloat("TargetDistance", std::numeric_limits<float>::max()); // ターゲットまでの距離
	SetVector3("TargetPosition", Vector3::Zero);				   // ターゲットの位置
}

void EnemyAI::OnAwake()
{
	LuaScript::OnAwake();
	if (const auto* renderer = owner->GetComponent<VMDLModelComponent>())
	{
		Vector3 center, size;
		if (const auto* model = renderer->Get_model(); model && model->GetLocalBounds(center, size))
			stateLabelOffset = center + Vector3(0.0f, size.y * 0.5f, 0.0f);
	}
	if (!HasScriptPath() && !initialScriptPath.empty()) Load(initialScriptPath);
}

void EnemyAI::WaitForCamera(const Vector3& centerOffset, float radius)
{
	cameraActivationCenter = centerOffset;
	cameraActivationRadius = std::max(radius, 0.0f);
	waitingForCamera = true;
}

void EnemyAI::OnStart()
{
	if (waitingForCamera) return;

	LuaScript::OnStart();
}

void EnemyAI::OnUpdate()
{
	PROFILE_FUNCTION();
	if (waitingForCamera)
	{
		StopMovement();
		if (!IsVisibleToCamera()) return;

		waitingForCamera = false;
		LuaScript::OnStart();
	}

	LuaScript::OnUpdate();
}

bool EnemyAI::IsVisibleToCamera() const
{
	Scene* scene = SceneManager::Instance().GetCurrentScene();
	Stage* stage = scene ? scene->GetCurrentStage() : nullptr;
	Camera* camera = stage ? stage->GetActiveCamera() : nullptr;

	return camera && camera->IsVisible(*owner, cameraActivationCenter, cameraActivationRadius);
}

void EnemyAI::OnDisabled()
{
	CallScript("Stop");
	StopMovement();
}

void EnemyAI::OnRender(const RenderContext& rc)
{
	if (!showDebug) return;

	DrawStateLabel(rc);
	if (!showSightDebug) return;

	const Actor* ownerActor = dynamic_cast<const Actor*>(owner);
	if (!ownerActor) return;

	// 視線判定のデバッグ描画
	const float searchRange = GetFloat("SearchRange", 20.0f);
	const float lostRange = std::max(GetFloat("LostRange", searchRange * 1.5f), searchRange);
	const Color white(1.0f, 1.0f, 1.0f, 1.0f);
	const Color lostRangeColor(1.0f, 0.65f, 0.15f, 1.0f);
	if (searchRange > 0.0f)
	{
		Game::Graphics::Instance().GetShapeRenderer()->DrawSphere(ownerActor->transform.position, searchRange, white);
	}
	if (lostRange > searchRange)
	{
		Game::Graphics::Instance().GetShapeRenderer()->DrawSphere(
			ownerActor->transform.position, lostRange, lostRangeColor);
	}

	PrimitiveRenderer* primitiveRenderer = Game::Graphics::Instance().GetPrimitiveRenderer();
	const float sightLength = GetFloat("SightRayLength", 30.0f);
	const float horizontalFov = std::clamp(GetFloat("SightHorizontalFov", 90.0f), 1.0f, 179.0f);
	const float verticalFov = std::clamp(GetFloat("SightVerticalFov", 60.0f), 1.0f, 179.0f);
	const float horizontalHalfAngle = RAD(horizontalFov * 0.5f);
	const float verticalHalfAngle = RAD(verticalFov * 0.5f);
	const float halfWidth = tanf(horizontalHalfAngle) * sightLength;
	const float halfHeight = tanf(verticalHalfAngle) * sightLength;
	const Matrix sightRotation = Matrix::CreateFromQuaternion(ownerActor->transform.rotation);

	Vector3 corners[4] = {Vector3(-halfWidth, -halfHeight, sightLength), Vector3(+halfWidth, -halfHeight, sightLength),
		Vector3(+halfWidth, +halfHeight, sightLength), Vector3(-halfWidth, +halfHeight, sightLength)};
	for (Vector3& corner : corners) corner = sightRayStart + Vector3::TransformNormal(corner, sightRotation);

	for (const Vector3& corner : corners) primitiveRenderer->DrawLine(sightRayStart, corner, white, white);
	for (int index = 0; index < 4; ++index)
		primitiveRenderer->DrawLine(corners[index], corners[(index + 1) % 4], white, white);

	primitiveRenderer->DrawLine(sightRayStart, sightRayEnd, white, white);
	if (sightRayHit) Game::Graphics::Instance().GetShapeRenderer()->DrawSphere(sightRayEnd, 0.1f, white);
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
	if (value && !movementLocked) FaceTarget();
	movementLocked = value;
	if (movementLocked) StopMovement();
}

void EnemyAI::MoveToTarget(float speed)
{
	if (movementLocked)
	{
		StopMovement();

		return;
	}

	if (!target || !GetBool("IsTargetInLostRange"))
	{
		StopMovement();

		return;
	}

	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();
	if (!navMeshAgent)
	{
		FaceTarget();

		return;
	}

	navMeshAgent->Set_speed(speed);
	navMeshAgent->MoveToTarget(target);
	FaceTarget();
}

void EnemyAI::StopMovement()
{
	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();
	if (navMeshAgent) navMeshAgent->Stop();
}

void EnemyAI::FaceTarget()
{
	if (!target || GetBool("RotationPaused")) return;

	Vector3 direction = target->transform.position - dynamic_cast<Actor*>(owner)->Get_transform()->position;
	direction.y = 0.0f;
	if (direction.LengthSquared() <= eps) return;

	const float targetYaw = atan2f(direction.x, direction.z);
	const Quaternion targetRotation = Quaternion::CreateFromYawPitchRoll(targetYaw, 0.0f, 0.0f);

	const float deltaTime = Game::Time::deltaTime;
	const float remainingAngle = expf(-trackingTurnSpeed * deltaTime);
	const float angularSpeed = GetFloat("TurnAngularSpeed");
	const float dot = fabsf(dynamic_cast<Actor*>(owner)->Get_transform()->rotation.Dot(targetRotation));
	const float angle = 2.0f * acosf(std::clamp(dot, 0.0f, 1.0f));
	const float turnAmount = angularSpeed > 0.0f ? std::min(1.0f, RAD(angularSpeed) * deltaTime / std::max(angle, eps))
												 : 1.0f - remainingAngle;
	const Quaternion currentRotation = dynamic_cast<Actor*>(owner)->Get_transform()->rotation;
	const Quaternion nextRotation = Quaternion::Slerp(currentRotation, targetRotation, turnAmount);
	dynamic_cast<Actor*>(owner)->Get_transform()->SetRotation(nextRotation);
}

void EnemyAI::UpdateSensors()
{
	PROFILE_FUNCTION();
	Actor* ownerActor = dynamic_cast<Actor*>(owner);
	if (!navMeshAgent) navMeshAgent = owner->GetComponent<NavMeshAgent>();

	const float searchRange = GetFloat("SearchRange", 20.0f);
	const float defaultLostRange = searchRange * 1.5f;
	const float configuredLostRange = GetFloat("LostRange", defaultLostRange);
	const float lostRange = std::max(configuredLostRange, searchRange);

	// 現在の相手を維持するか、新しい相手を探す
	const float closestDistance = UpdateTarget(ownerActor, searchRange, lostRange);

	const bool hasTarget = target;
	const bool inSearchRange = hasTarget && closestDistance <= searchRange;
	const bool inLostRange = hasTarget && closestDistance <= lostRange;
	const Vector3 targetPosition = hasTarget ? target->transform.position : Vector3::Zero;

	SetBool("HasTarget", hasTarget);
	SetBool("IsTargetInSearchRange", inSearchRange);
	SetBool("IsTargetInLostRange", inLostRange);
	SetFloat("TargetDistance", closestDistance);
	SetVector3("TargetPosition", targetPosition);

	UpdateTurnSensors(hasTarget);
	UpdateSightRay();
	if (target && target == lockedTarget)
	{
		SetBool("IsTargetInSightAngle", true);
		SetBool("IsTargetVisible", true);
	}
}

float EnemyAI::UpdateTarget(Actor* ownerActor, float searchRange, float lostRange)
{
	PROFILE_FUNCTION();

	float closestDistance = std::numeric_limits<float>::max();
	if (ownerActor)
	{
		bool targetIsValid = false;

		for (Actor* actor : Actor::FindAll())
		{
			if (!actor || actor == ownerActor || actor->IsPendingDestroy()) continue;
			if (actor != target || !actor->Is_active()) continue;

			closestDistance = Vector3::Distance(actor->transform.position, ownerActor->transform.position);
			targetIsValid = closestDistance <= lostRange;
			break;
		}

		if (!targetIsValid)
		{
			if (lockedTarget == target) lockedTarget = nullptr;
			target = nullptr;
			closestDistance = std::numeric_limits<float>::max();
		}

		if (!target)
		{
			for (Actor* actor : Actor::FindAll())
			{
				if (!actor || actor == ownerActor) continue;
				if (actor->IsPendingDestroy() || !actor->Is_active()) continue;
				if (!actor->CompareTag(targetTag)) continue;

				const Vector3 candidatePosition = actor->transform.position;
				const Vector3 ownerPosition = ownerActor->transform.position;

				const float distance = Vector3::Distance(candidatePosition, ownerPosition);
				if (distance > searchRange || distance >= closestDistance) continue;

				closestDistance = distance;
				target = actor;
			}
		}
	}
	else
	{
		target = nullptr;
		lockedTarget = nullptr;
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
	// 0も進行方向に揃った正しい角度最終目的地への角度に置き換えない
	const bool manualMovement = navMeshAgent && navMeshAgent->Is_manualUpdate();
	const float turnAngle =
		navMeshAgent && (hasDestination || manualMovement) ? navMeshAgent->Get_currentTurnAngle() : 0.0f;
	const float configuredThreshold = GetFloat("TurnThreshold", 15.0f);
	const float thresholdDegrees = std::max(configuredThreshold, 0.0f);
	const float turnThreshold = RAD(thresholdDegrees);
	SetBool("HasDestination", hasDestination);

	const bool turning =
		manualMovement ? navMeshAgent->Is_turning() : hasDestination && fabsf(turnAngle) > turnThreshold;
	SetBool("IsTurning", turning);
	Vector3 toTarget = hasTarget && target
						   ? target->transform.position - dynamic_cast<Actor*>(owner)->Get_transform()->position
						   : Vector3::Zero;
	toTarget.y = 0.0f;

	const float targetAngle = toTarget.LengthSquared() > eps
								  ? atan2f(toTarget.Dot(dynamic_cast<Actor*>(owner)->Get_transform()->GetRight()),
										toTarget.Dot(dynamic_cast<Actor*>(owner)->Get_transform()->GetForward()))
								  : 0.0f;
	SetFloat("TargetTurnAngle", DEG(targetAngle));
	SetBool("IsFacingTarget", hasTarget && fabsf(targetAngle) <= turnThreshold);
	SetFloat("TurnAngle", DEG(turnAngle));
}

void EnemyAI::UpdateSightRay()
{
	PROFILE_FUNCTION();
	const Actor* ownerActor = dynamic_cast<const Actor*>(owner);
	if (!ownerActor)
	{
		SetBool("IsTargetInSightAngle", false);
		SetBool("IsTargetVisible", false);

		return;
	}

	const float rayLength = GetFloat("SightRayLength", 30.0f);
	const float rayHeight = GetFloat("SightRayHeight", 1.0f);
	const float targetHeight = GetFloat("SightTargetHeight", 1.0f);
	const float horizontalFov = std::clamp(GetFloat("SightHorizontalFov", 90.0f), 1.0f, 179.0f);
	const float verticalFov = std::clamp(GetFloat("SightVerticalFov", 60.0f), 1.0f, 179.0f);

	Vector3 forward = ownerActor->transform.GetForward();
	Vector3 right = ownerActor->transform.GetRight();
	Vector3 up = Vector3::TransformNormal(Vector3::Up, Matrix::CreateFromQuaternion(ownerActor->transform.rotation));
	if (forward.LengthSquared() <= eps) forward = Vector3::UnitZ;
	if (right.LengthSquared() <= eps) right = Vector3::UnitX;
	if (up.LengthSquared() <= eps) up = Vector3::UnitY;
	forward.Normalize();
	right.Normalize();
	up.Normalize();

	sightRayStart = ownerActor->transform.position + up * rayHeight;
	sightRayEnd = sightRayStart + forward * rayLength;
	sightRayHit = false;
	if (!target)
	{
		SetBool("IsTargetInSightAngle", false);
		SetBool("IsTargetVisible", false);

		return;
	}

	const Vector3 targetPoint = target->transform.position + Vector3::Up * targetHeight;
	Vector3 toTarget = targetPoint - sightRayStart;

	const float targetDistance = toTarget.Length();
	if (targetDistance <= eps)
	{
		SetBool("IsTargetInSightAngle", true);
		SetBool("IsTargetVisible", true);
		sightRayEnd = targetPoint;

		return;
	}

	const float forwardDistance = toTarget.Dot(forward);
	const float rightDistance = toTarget.Dot(right);
	const float upDistance = toTarget.Dot(up);
	const float horizontalAngle = DEG(atan2f(rightDistance, forwardDistance));
	const float forwardDistanceSquared = forwardDistance * forwardDistance;
	const float rightDistanceSquared = rightDistance * rightDistance;
	const float horizontalDistance = sqrtf(forwardDistanceSquared + rightDistanceSquared);
	const float verticalAngle = DEG(atan2f(upDistance, horizontalDistance));
	const float horizontalHalfFov = horizontalFov * 0.5f;
	const float verticalHalfFov = verticalFov * 0.5f;
	const bool inSightAngle = forwardDistance > 0.0f && targetDistance <= rayLength &&
							  fabsf(horizontalAngle) <= horizontalHalfFov && fabsf(verticalAngle) <= verticalHalfFov;
	SetBool("IsTargetInSightAngle", inSightAngle);
	if (!inSightAngle)
	{
		SetBool("IsTargetVisible", false);

		return;
	}

	toTarget /= targetDistance;
	sightRayEnd = targetPoint;
	PhysicsManager::PhysicsRaycastHit hit;
	if (PhysicsManager::Instance().Raycast(
			sightRayStart, toTarget, targetDistance + 0.25f, hit, Layers::Get("Enemy"), ownerActor))
	{
		sightRayHit = true;
		sightRayEnd = hit.position;
		SetBool("IsTargetVisible", hit.layerId == Layers::Get("Player"));

		return;
	}

	SetBool("IsTargetVisible", false);
}

// vstg editorから持ってきた
void EnemyAI::DrawStateLabel(const RenderContext& rc) const
{
	if (!showStateLabel || stateName.empty() || !rc.camera) return;

	auto* transformActor = dynamic_cast<Actor*>(owner);
	auto* transformStage = dynamic_cast<Stage*>(owner);
	const Transform* transform = transformActor	  ? transformActor->Get_transform()
								 : transformStage ? transformStage->Get_transform()
												  : nullptr;
	if (!transform) return;

	const Vector3 anchor = Vector3::Transform(stateLabelOffset, transform->GetMatrix());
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

void EnemyAI::OnDrawGUI()
{
	ImGui::Checkbox("視界のデバッグ表示", &showSightDebug);
	ImGui::Checkbox("頭上に状態名を表示", &showStateLabel);
	ImGui::Separator();
	ImGui::Text("カメラに映るまで待機: %s", waitingForCamera ? "はい" : "いいえ");
	ImGui::Text("現在の状態: %s", stateName.c_str());
	ImGui::Text("ターゲット: %s", target ? target->Get_name().c_str() : "なし");
	ImGui::Text("固定ターゲット: %s", lockedTarget ? lockedTarget->Get_name().c_str() : "なし");
	ImGui::Text("ターゲットまでの距離: %.2f", GetFloat("TargetDistance"));
	ImGui::Text("索敵範囲内: %s", GetBool("IsTargetInSearchRange") ? "はい" : "いいえ");
	ImGui::Text("追跡範囲内: %s", GetBool("IsTargetInLostRange") ? "はい" : "いいえ");
	ImGui::Text("視野角内: %s", GetBool("IsTargetInSightAngle") ? "はい" : "いいえ");
	ImGui::Text("ターゲットを視認: %s", GetBool("IsTargetVisible") ? "はい" : "いいえ");
	ImGui::Text("移動先あり: %s", GetBool("HasDestination") ? "はい" : "いいえ");
	ImGui::Text("旋回中: %s (%.1f 度)", GetBool("IsTurning") ? "はい" : "いいえ", GetFloat("TurnAngle"));
	ImGui::Text("ナビメッシュ: %s", navMeshAgent ? navMeshAgent->Get_statusMessage().c_str() : "未取得");
	ImGui::Text("移動速度: %.2f", navMeshAgent ? navMeshAgent->Get_currentSpeed() : 0.0f);
	if (showStateLabel) ImGui::DragFloat("状態名の表示高さ", &stateLabelOffset.y, 0.1f);

	float searchRange = GetFloat("SearchRange", 20.0f);
	if (ImGui::DragFloat("索敵距離", &searchRange, 0.25f, 0.0f, 1000.0f)) SetSearchRange(searchRange);
	float lostRange = GetFloat("LostRange", searchRange * 1.5f);
	if (ImGui::DragFloat("追跡解除距離", &lostRange, 0.25f, searchRange, 1000.0f))
	{
		Set_lostRange(lostRange);
	}

	float sightRayLength = GetFloat("SightRayLength", 30.0f);
	if (ImGui::DragFloat("視線の長さ", &sightRayLength, 0.25f, 0.0f, 1000.0f))
		SetFloat("SightRayLength", std::max(sightRayLength, 0.0f));
	float sightRayHeight = GetFloat("SightRayHeight", 1.0f);
	if (ImGui::DragFloat("視線の開始高さ", &sightRayHeight, 0.05f, 0.0f, 100.0f))
		SetFloat("SightRayHeight", std::max(sightRayHeight, 0.0f));
	float sightTargetHeight = GetFloat("SightTargetHeight", 1.0f);
	if (ImGui::DragFloat("視線の対象高さ", &sightTargetHeight, 0.05f, 0.0f, 100.0f))
		SetFloat("SightTargetHeight", std::max(sightTargetHeight, 0.0f));
	float horizontalFov = GetFloat("SightHorizontalFov", 90.0f);
	if (ImGuiToolKit::DragRotFloat("水平視野角", &horizontalFov, 0.5f, 1.0f, 179.0f))
		SetFloat("SightHorizontalFov", std::clamp(horizontalFov, 1.0f, 179.0f));
	float verticalFov = GetFloat("SightVerticalFov", 60.0f);
	if (ImGuiToolKit::DragRotFloat("垂直視野角", &verticalFov, 0.5f, 1.0f, 179.0f))
		SetFloat("SightVerticalFov", std::clamp(verticalFov, 1.0f, 179.0f));
	ImGuiToolKit::DragSpeedFloat("追従時の旋回速度", &trackingTurnSpeed, 0.1f, 0.0f, 30.0f);

	float turnThreshold = GetFloat("TurnThreshold", 15.0f);
	if (ImGuiToolKit::DragRotFloat("旋回開始角度", &turnThreshold, 0.5f, 0.0f, 180.0f))
		SetFloat("TurnThreshold", std::max(turnThreshold, 0.0f));
}

void EnemyAI::AddAction(const std::string& name, Action enter, Action update, Action late, Action exit)
{
	actions[name] = {std::move(enter), std::move(update), std::move(late), std::move(exit)};
}

bool EnemyAI::GetBool(const std::string& name, bool fallback) const
{
	auto found = bools.find(name);

	return found != bools.end() ? found->second : fallback;
}

float EnemyAI::GetFloat(const std::string& name, float fallback) const
{
	auto found = floats.find(name);

	return found != floats.end() ? found->second : fallback;
}

void EnemyAI::BindEnvironment(sol::environment& environment)
{
	environment["GetBool"] = [this](const std::string& name) { return GetBool(name); };
	environment["GetFloat"] = [this](const std::string& name) { return GetFloat(name); };
	environment["SetBool"] = [this](const std::string& name, bool value) { SetBool(name, value); };
	environment["SetFloat"] = [this](const std::string& name, float value) { SetFloat(name, value); };
	environment["SetState"] = [this](const std::string& name) { stateName = name; };
	environment["Action"] = [this](const std::string& name, int phase) {
		auto found = actions.find(name);
		if (found == actions.end() || phase < 1 || phase > 4) return;

		const auto& action = found->second[phase - 1];
		if (action) action();
	};
	environment["GetVector3"] = [this, environmentState = environment.lua_state()](const std::string& name) {
		auto found = vectors.find(name);
		const Vector3 value = found != vectors.end() ? found->second : Vector3::Zero;
		sol::state_view state(environmentState);

		return state.create_table_with("x", value.x, "y", value.y, "z", value.z);
	};
	environment["GetTargetsInSearchRange"] = [this, environmentState = environment.lua_state()]() {
		sol::state_view state(environmentState);
		sol::table result = state.create_table();
		int index = 1;

		for (Actor* actor : Actor::FindAllByTag(targetTag))
		{
			if (!actor || actor == owner || actor->IsPendingDestroy() || !actor->Is_active()) continue;
			if (!actor->CompareTag(targetTag)) continue;

			const Vector3 position = actor->transform.position;

			const float distance = Vector3::Distance(position, dynamic_cast<Actor*>(owner)->Get_transform()->position);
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

void EnemyAI::OnEnabled()
{
	if (waitingForCamera) return;

	CallScript("Start");
}

void EnemyAI::OnLateUpdate()
{
	PROFILE_FUNCTION();
	if (waitingForCamera) return;

	CallScript("LateUpdate");
}
