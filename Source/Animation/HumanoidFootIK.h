#pragma once

#include "Resource/VMDLModel.h"
#include "Core/Object/Component.h"
#include "FootIK.h"

class Animator;

class HumanoidFootIK : public Component
{
public:
	void OnAwake() override;
	HumanoidFootIK(Object* owner, LayerId layerId, VMDLModel* model, Animator* animator, const char* activeStateName,
		const char* pelvisName, const char* thighLName, const char* calfLName, const char* footLName,
		const char* ballLName, const char* thighRName, const char* calfRName, const char* footRName,
		const char* ballRName);
	~HumanoidFootIK() override = default;

	void LateUpdate() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_BONE " 人型足の接地補正";
	}
	int GetUpdateOrder() const override
	{
		return 200;
	}

	void SetRay(float up, float down, float contactOffset);
	void SetHipOffsetLimit(float minOffsetY, float maxOffsetY);

private:
	bool ShouldUseIK() const;
	float GetVmdlFootWeight(int footIndex) const;
	void GetRaySettings(int footIndex, Vector3& startOffset, float& length, Vector3& syncOffset) const;
	void ApplyHipOffset(const Vector3& baseHipLocalPosition);
	void ResetHipOffset(const Vector3& baseHipLocalPosition);

	LayerId layerId;
	std::string legNames[8];
	VMDLModel* model = nullptr;
	Animator* animator = nullptr;
	FootIK* footIK_L = nullptr;
	FootIK* footIK_R = nullptr;
	int hipNodeIndex = -1;

	std::string activeStateName = "Idle";
	float rayUp = 0.2f;
	float rayDown = 0.5f;
	float contactOffset = 0.01f;
	float minHipOffsetY = -0.2f;
	float maxHipOffsetY = 0.0f;
	float visualHipOffsetY = 0.0f;

	// インスペクタ
	ImGui::bynder_view<float> rayUpView{this, "レイの上方向の長さ", rayUp, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 3.0f}};
	ImGui::bynder_view<float> rayDownView{this, "レイの下方向の長さ", rayDown, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 5.0f}};
	ImGui::bynder_view<float> contactOffsetView{this, "接地の浮かせ量", contactOffset, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = 0.2f}};
	ImGui::bynder_view<float> visualHipView{this, "腰の見た目の高さ補正", visualHipOffsetY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -1.0f, .max = 1.0f}};
	ImGui::bynder_view<float> minHipView{this, "腰の高さ補正の下限", minHipOffsetY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -1.0f, .max = 0.0f}};
	ImGui::bynder_view<float> maxHipView{this, "腰の高さ補正の上限", maxHipOffsetY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -1.0f, .max = 1.0f}};
};
