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
	const char* GetDebugName() const override
	{
		return ICON_FA_EYE " 注視点";
	}

	float GetMaxAngleYawDegrees() const
	{
		return DEG(maxAngleYaw);
	}
	float GetMaxAnglePitchDegrees() const
	{
		return DEG(maxAnglePitch);
	}
	GETTER(target)
	GETTER(filterTags)
	GETTER(lookDistance)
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

	// インスペクタ
	ImGui::bynder_text foundText{this, "found", [this] { return found; }};
	ImGui::bynder_view<Vector3> targetView{this, "Target", target, true, ImGui::FlagType::standard, {.speed = 0.01f}};
	ImGui::bynder_view<float> lookDistanceView{this, "範囲", lookDistance, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 1000.0f}};
	ImGui::bynder_view<float> maxYawView{this, "最大 Yaw", maxAngleYaw, true, ImGui::FlagType::degrees, {.speed = 0.1f, .min = 0.0f, .max = 180.0f, .radian = true}};
	ImGui::bynder_view<float> maxPitchView{this, "最大 Pitch", maxAnglePitch, true, ImGui::FlagType::degrees, {.speed = 0.1f, .min = 0.0f, .max = 180.0f, .radian = true}};
	ImGui::bynder_view<float> smoothSpeedView{this, "Smooth Speed", smoothSpeed, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 100.0f}};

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
