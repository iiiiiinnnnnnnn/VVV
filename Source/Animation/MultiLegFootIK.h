#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "FootIK.h"
#include "Resource/VMDLModel.h"

class Animator;

class MultiLegFootIK : public Component
{
public:
	MultiLegFootIK(Object* owner, LayerId layerId, VMDLModel* model, Animator* animator = nullptr);
	~MultiLegFootIK() override = default;

	void LateUpdate() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_BONE " 多脚の接地補正";
	}
	int GetUpdateOrder() const override
	{
		return 200;
	}

	void AddLeg(const char* rootName, const char* midName, const char* tipName, const char* contactName = nullptr);
	int AddLegsFromVmdlSettings();
	void SetRay(float up, float down, float contactOffset);
	bool HasGroundContact() const;

private:
	void UpdateModelTransform();
	void ApplyFootSettings();
	float GetFootIKWeight(int footIndex) const;
	void GetRaySettings(int footIndex, Vector3& startOffset, float& length, Vector3& syncOffset) const;

	VMDLModel* model = nullptr;
	Animator* animator = nullptr;
	LayerId layerId = 0;
	int waistNodeIndex = -1;
	std::vector<FootIK*> footIKs;
	std::vector<std::vector<std::string>> footTargetNames;
	float modelVisualOffsetY = -0.06f;
	float rayUp = 1.0f;
	float rayDown = 5.0f;
	float contactOffset = 0.295f;
	float maxUpCorrection = 2.0f;
	float maxDownCorrection = 5.0f;
	bool showFootDebug = true;
	bool preventGroundPenetration = false;

	// インスペクタ
	ImGui::bynder_view<float> visualOffsetView{this, "モデルの見た目の高さ補正", modelVisualOffsetY, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -2.0f, .max = 2.0f}};
	ImGui::bynder_view<float> rayUpView{this, "レイの上方向の長さ", rayUp, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = FLT_MAX}};
	ImGui::bynder_view<float> rayDownView{this, "レイの下方向の長さ", rayDown, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = FLT_MAX}};
	ImGui::bynder_view<float> contactOffsetView{this, "接地の浮かせ量", contactOffset, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = FLT_MAX}};
	ImGui::bynder_view<float> maxUpView{this, "上への補正の上限", maxUpCorrection, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = FLT_MAX}};
	ImGui::bynder_view<float> maxDownView{this, "下への補正の上限", maxDownCorrection, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = FLT_MAX}};
	ImGui::bynder_view<bool> footDebugView{this, "足のデバッグ表示", showFootDebug, true, ImGui::FlagType::onoff, {}, [this] { ApplyFootSettings(); }};
	void DrawFootStatus() const;
	ImGui::bynder_custom footStatus{this, "接地状態", [this] { DrawFootStatus(); }};

public:
	SETTER(waistNodeIndex)
	SETTER(modelVisualOffsetY)
	SETTER(contactOffset)
	SETTER(maxUpCorrection)
	SETTER(maxDownCorrection)
	SETTER(preventGroundPenetration)
};
