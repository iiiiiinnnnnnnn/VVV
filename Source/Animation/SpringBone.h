#pragma once

#include "Core/Foundation/Property.h"

#include "Physics/Core/PhysicsComponent.h"
#include "Resource/VMDLModel.h"

class SpringBoneCollider;

class SpringBone : public PhysicsComponent
{
public:
	struct Bone
	{
		int nodeIndex = -1;

		Vector3 localPosition = Vector3::Zero;
		Quaternion localRotation = Quaternion::Identity;

		Matrix worldTransform = Matrix::Identity;
		Vector3 currentWorldPosition = Vector3::Zero;
		Vector3 oldWorldPosition = Vector3::Zero;
	};

	SpringBone(Object* owner, LayerId layerId, VMDLModel* model, std::vector<std::string> boneContainNames);
	SpringBone(Object* owner, LayerId layerId, VMDLModel* model, int rootNodeIndex, float stiffness, float drag);

	~SpringBone() override = default;

	void LateUpdate() override;
	void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override
	{
		return ICON_FA_BONE " ボーンの揺れ";
	}

	void Reset();
	void SetAngleLimits(const Vector3& minimum, const Vector3& maximum);

private:
	void BuildBones(const std::vector<std::string>& boneContainNames);
	void BuildBones(int rootNodeIndex);

	Bone* FindBone(int nodeIndex);
	const Bone* FindBone(int nodeIndex) const;

	void ApplyCapsuleCollision(Vector3& worldPosition) const;
	int GetNodeDepth(int nodeIndex) const;
	void ApplyAngleLimit(
		Vector3& position, const Vector3& origin, const Vector3& restDirection, float boneLength) const;
	Quaternion ApplyAxisAngleLimits(
		Vector3& position, const Matrix& baseWorld, const Vector3& localDirection, float boneLength) const;

	static bool ContainsAnyName(const std::string& nodeName, const std::vector<std::string>& boneContainNames);

private:
	std::vector<Bone> bones;
	std::vector<SpringBoneCollider*> colliders;

	Vector3 gravity = {0.0f, -0.3f, 0.0f};
	float damping = 0.5f;
	float maxVelocity = 0.3f;

	float collisionRadius = 0.03f;
	float stiffness = 0.05f;
	float maxAngleDegrees = 180.0f;
	Vector3 minAnglesDegrees = {-180.0f, -180.0f, -180.0f};
	Vector3 maxAnglesDegrees = {180.0f, 180.0f, 180.0f};
	float maxSubStepTime = 1.0f / 120.0f;
	int maxSubSteps = 16;
	int solverIterations = 4;

	bool drawBones = true;
	bool initialized = false;
	bool useUnscaledTime = false;

	VMDLModel* model = nullptr;

	// インスペクタ
	ImGui::bynder_button resetButton{this, "物理初期化", [this] { Reset(); }};
	ImGui::bynder_view<Vector3> gravityView{this, "重力", gravity, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -10.0f, .max = 10.0f}};
	ImGui::bynder_view<float> dampingView{this, "減衰", damping, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = 1.0f}};
	ImGui::bynder_view<float> maxVelocityView{this, "最大Velocity", maxVelocity, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 10.0f}};
	ImGui::bynder_view<float> collisionRadiusView{this, "Collision Radius", collisionRadius, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = 1.0f}};
	ImGui::bynder_view<float> stiffnessView{this, "Stiffness", stiffness, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = 1.0f}};
	ImGui::bynder_view<float> maxAngleView{this, "Max Angle", maxAngleDegrees, true, ImGui::FlagType::degrees, {.speed = 0.5f, .min = 0.0f, .max = 180.0f}};
	ImGui::bynder_view<Vector3> minAnglesView{this, "Min XYZ (deg)", minAnglesDegrees, true, ImGui::FlagType::standard, {.speed = 0.5f, .min = -180.0f, .max = 180.0f}, [this] { SetAngleLimits(minAnglesDegrees, maxAnglesDegrees); }};
	ImGui::bynder_view<Vector3> maxAnglesView{this, "Max XYZ (deg)", maxAnglesDegrees, true, ImGui::FlagType::standard, {.speed = 0.5f, .min = -180.0f, .max = 180.0f}, [this] { SetAngleLimits(minAnglesDegrees, maxAnglesDegrees); }};
	ImGui::bynder_view<float> subStepTimeView{this, "Max SubStep Time", maxSubStepTime, true, ImGui::FlagType::standard, {.speed = 0.0001f, .min = 0.001f, .max = 0.1f}};
	ImGui::bynder_view<int> maxSubStepsView{this, "Max SubSteps", maxSubSteps, true, ImGui::FlagType::standard, {.speed = 1.0f, .min = 1, .max = 16}};
	ImGui::bynder_view<int> iterationsView{this, "Solver Iterations", solverIterations, true, ImGui::FlagType::standard, {.speed = 1.0f, .min = 1, .max = 12}};
	ImGui::bynder_view<bool> drawBonesView{this, "Draw Bones", drawBones, true, ImGui::FlagType::onoff};
	ImGui::bynder_text bonesText{this, "Bones", [this] { return std::format("{}", bones.size()); }};
	ImGui::bynder_text collidersText{this, "Colliders", [this] { return std::format("{}", colliders.size()); }};

public:
	SETTER(colliders)
	SETTER(useUnscaledTime)
	SETTER_VALUE(maxAngleDegrees, std::clamp(value, 0.0f, 180.0f))
};
