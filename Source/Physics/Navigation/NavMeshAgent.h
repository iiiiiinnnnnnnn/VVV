#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class Actor;
class CharacterController;

class NavMeshAgent : public Component
{
public:
	NavMeshAgent(Object* owner);

	void Update() override;
	void UpdateMovement();
	IS(manualUpdate)
	IS(turning)
	bool FacePosition(const Vector3& position);
	const char* GetDebugName() const override { return ICON_FA_MAP " ナビメッシュ移動"; }

	// Bypass pathfinding without charge-specific cliff/contact stops.
	void MoveToTarget(Actor* targetActor);
	void MoveToPosition(const Vector3& targetPosition);
	bool MoveToRandomPosition(float minDistance, float maxDistance);
	void Stop();

	GETTER(speed)
	GETTER(stoppingDistance)
	GETTER(currentSpeed)
	GETTER(currentTurnAngle)
	GETTER(lastMoveDelta)
	GETTER(destination)
	bool HasDestination() const { return hasDestination; }
	GETTER(statusMessage)

private:
	Actor* FindTargetByTag();
	void RotateTowards(Actor* actor, const Vector3& direction);
	bool MoveToPosition(Actor* actor, const Vector3& targetPosition);

	Actor* target = nullptr;
	CharacterController* characterController = nullptr;
	std::string targetTag = "Player";
	std::string statusMessage;
	bool manualUpdate = false;
	bool stayOnNavMesh = false;
	bool turning = false;
	float turnThreshold = 0.0f;
	bool autoMove = false;
	bool hasDestination = false;
	bool chaseTargetTag = false;
	bool rotateToMoveDirection = true;
	bool movementPaused = false;
	bool rotationPaused = false;
	bool chargeMovement = false;
	bool directMovement = false;
	Vector3 destination = Vector3::Zero;
	Vector3 chargeDirection = Vector3::Zero;
	float randomMinDistance = 3.0f;
	float randomMaxDistance = 10.0f;
	float stoppingDistance = 1.5f;
	float turnSpeed = 8.0f;
	float angularSpeed = 0.0f;
	float currentTurnAngle = 0.0f;
	Vector3 lastMoveDelta = Vector3::Zero;
	float currentSpeed = 0.0f;
	float speed = 3.5f;

	// インスペクタ
	ImGui::bynder_view<bool> autoMoveView{this, "Auto Move", autoMove, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<bool> chaseTagView{this, "Chase Target Tag", chaseTargetTag, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<std::string> targetTagView{this, "Target Tag", targetTag, true, ImGui::FlagType::standard};
	ImGui::bynder_view<bool> rotateView{this, "Rotate To Move Direction", rotateToMoveDirection, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<bool> pausedView{this, "Movement Paused", movementPaused, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<float> speedView{this, "Speed", speed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 30.0f}};
	ImGui::bynder_view<float> stoppingView{this, "Stopping Distance", stoppingDistance, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 20.0f}};
	ImGui::bynder_view<float> turnSpeedView{this, "Turn Speed", turnSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 30.0f}};
	ImGui::bynder_view<float> randomMinView{this, "Random Min Distance", randomMinDistance, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_view<float> randomMaxView{this, "Random Max Distance", randomMaxDistance, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 100.0f}};
	ImGui::bynder_button randomButton{this, "Move To Random Position", [this] { MoveToRandomPosition(randomMinDistance, randomMaxDistance); }};
	ImGui::bynder_text statusText{this, "状態", [this] { return statusMessage; }};

public:
	SETTER(speed)
	SETTER(manualUpdate)
	SETTER(stayOnNavMesh)
	SETTER(target)
	SETTER(targetTag)
	SETTER(autoMove)
	SETTER(movementPaused)
	SETTER(rotationPaused)
	SETTER(chargeMovement)
	SETTER(directMovement)
	SETTER_VALUE(turnThreshold, RAD(std::max(value, 0.0f)))
	SETTER_VALUE(angularSpeed, std::max(value, 0.0f))
	SETTER_VALUE(turnSpeed, std::max(value, 0.0f))
	SETTER_VALUE(stoppingDistance, std::max(value, 0.0f))
};
