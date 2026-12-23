#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class Animator;
class CharacterController;

class CharacterMotorComponent : public Component
{
  public:
	void OnAwake() override;
	CharacterMotorComponent(Object* owner, Animator* animator, CharacterController* characterController);

	void OnUpdate() override;
	void OnDrawGUI() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_COG " キャラクターモーター";
	}

	void SetRootMotionNode(const std::string& nodeName);
	void SetGroundSnapDistance(float upDistance, float downDistance);

	GETTER(rootMotionDelta)
	GETTER(lastMoveDelta)
	GETTER(verticalVelocity)
	IS(grounded)

  private:
	int GetUpdateOrder() const override
	{
		return 150;
	}
	bool RaycastGround(Vector3& position, Vector3& normal) const;
	void UpdateGravity();
	void SnapToGroundIfNeeded();

	Animator* animator = nullptr;
	CharacterController* characterController = nullptr;
	Vector3 externalVelocity = Vector3::Zero;
	Vector3 rootMotionDelta = Vector3::Zero;
	Vector3 lastMoveDelta = Vector3::Zero;
	float rootMotionScale = 1.0f;
	float gravity = -9.81f;
	float verticalVelocity = 0.0f;
	float groundSnapUpDistance = 0.2f;
	float groundSnapDownDistance = 0.5f;
	float groundSnapSpeed = 30.0f;
	float minimumGroundNormalY = 0.35f;
	bool useGravity = true;
	bool useRootMotion = true;
	bool useGroundSnap = true;
	bool grounded = false;

  public:
	SETTER(externalVelocity)
	SETTER(useRootMotion)
	SETTER(gravity)
	SETTER(useGravity)
	SETTER(useGroundSnap)
	SETTER_VALUE(rootMotionScale, (std::max)(value, 0.0f))
};
