#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class VMDLModel;

class LookAt : public Component
{
  public:
	LookAt(Object* owner, VMDLModel* model, const std::string& nodeName1, const std::string& nodeName2 = "",
		const std::string& nodeName3 = "");
	~LookAt() override = default;
	void Update() override;
	void LateUpdate() override;
	void Render(const RenderContext& rc) override;
	void DrawGUI() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_EYE " 注視点";
	}

	GETTER(target)
	GETTER(filterTags)
	GETTER(lookDistance)
	float GetMaxAngleYawDegrees() const
	{
		return DEG(maxAngleYaw);
	}
	float GetMaxAnglePitchDegrees() const
	{
		return DEG(maxAnglePitch);
	}
	GETTER(maxAngleYaw)
	GETTER(maxAnglePitch)
	GETTER(smoothSpeed)

  private:
	struct LookNode
	{
		int nodeIndex = -1;
		Vector3 forward = Vector3::UnitZ;
		Vector3 right = Vector3::UnitX;
		Vector3 up = Vector3::UnitY;
		float currentYaw = 0.0f;
		float currentPitch = 0.0f;
	};

	void InitializeNode(LookNode& lookNode, const std::string& nodeName, const Matrix& modelRotation);
	void UpdateNode(LookNode& lookNode, float weight, float rate);

	std::array<LookNode, 3> lookNodes;
	Vector3 target;
	std::vector<std::string> filterTags;
	bool found = false;
	float lookDistance = 24.0f;
	VMDLModel* model;
	float maxAngleYaw = RAD(160.0f);
	float maxAnglePitch = RAD(0.0f);
	float smoothSpeed = 6.0f;

  public:
	SETTER(target)
	SETTER(filterTags)
	SETTER(lookDistance)
	SETTER(maxAngleYaw)
	SETTER(maxAnglePitch)
	SETTER(smoothSpeed)
	SETTER_NAMED(maxAngleYaw, maxAngleYawDegrees, RAD(value))
	SETTER_NAMED(maxAnglePitch, maxAnglePitchDegrees, RAD(value))
};
