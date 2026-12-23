#include "HumanoidFootIK.h"

#include "Gameplay/Component/ActorHitstopComponent.h"
#include "Animator.h"
#include "Application/Time/GameTime.h"
#include "Core/Object/Object.h"

using std::max;
using std::min;

HumanoidFootIK::HumanoidFootIK(Object* owner, LayerId layerId, VMDLModel* model, Animator* animator,
	const char* activeStateName, const char* pelvisName, const char* thighLName, const char* calfLName,
	const char* footLName, const char* ballLName, const char* thighRName, const char* calfRName, const char* footRName,
	const char* ballRName)
	: Component(owner), layerId(layerId),
	  legNames{thighLName ? thighLName : "", calfLName ? calfLName : "", footLName ? footLName : "",
		  ballLName ? ballLName : "", thighRName ? thighRName : "", calfRName ? calfRName : "",
		  footRName ? footRName : "", ballRName ? ballRName : ""},
	  model(model), animator(animator)
{
	if (activeStateName)
	{
		this->activeStateName = activeStateName;
	}

	if (model && pelvisName)
	{
		hipNodeIndex = model->GetNodeIndex(pelvisName);
	}
}

void HumanoidFootIK::OnAwake()
{
	if (owner && model)
	{
		footIK_L = owner->AddComponent<FootIK>(layerId, model, legNames[0].c_str(), legNames[1].c_str(),
			legNames[2].c_str(), legNames[3].empty() ? nullptr : legNames[3].c_str());

		footIK_R = owner->AddComponent<FootIK>(layerId, model, legNames[4].c_str(), legNames[5].c_str(),
			legNames[6].c_str(), legNames[7].empty() ? nullptr : legNames[7].c_str());

		footIK_L->Set_inspectorParent(this);
		footIK_R->Set_inspectorParent(this);

		const auto& poles = model->Get_vmdlIKPoles();
		if (footIK_L && !poles.empty() && poles[0].custom) footIK_L->SetPoleLocalPosition(poles[0].position);
		if (footIK_R && poles.size() > 1 && poles[1].custom) footIK_R->SetPoleLocalPosition(poles[1].position);
	}
}

void HumanoidFootIK::LateUpdate()
{
	if (ActorHitstopComponent::IsModelStopping(owner, model)) return;

	if (!model) return;

	Vector3 baseHipLocalPosition = Vector3::Zero;
	if (hipNodeIndex >= 0)
	{
		baseHipLocalPosition = model->Get_nodes()[hipNodeIndex].position;
	}
	if (footIK_L) footIK_L->Set_ikWeight(GetVmdlFootWeight(0));
	if (footIK_R) footIK_R->Set_ikWeight(GetVmdlFootWeight(1));

	if (!ShouldUseIK())
	{
		ResetHipOffset(baseHipLocalPosition);

		return;
	}

	if (footIK_L && footIK_L->Is_ikEnabled())
	{
		Vector3 startOffset;
		Vector3 syncOffset;

		float length = 0.0f;
		GetRaySettings(0, startOffset, length, syncOffset);
		footIK_L->UpdateGroundTarget(startOffset, length, contactOffset, syncOffset);
	}

	if (footIK_R && footIK_R->Is_ikEnabled())
	{
		Vector3 startOffset;
		Vector3 syncOffset;

		float length = 0.0f;
		GetRaySettings(1, startOffset, length, syncOffset);
		footIK_R->UpdateGroundTarget(startOffset, length, contactOffset, syncOffset);
	}

	ApplyHipOffset(baseHipLocalPosition);

	if (footIK_L && footIK_L->Is_ikEnabled())
	{
		footIK_L->SolveIK(model->Get_worldTransform());
	}

	if (footIK_R && footIK_R->Is_ikEnabled())
	{
		footIK_R->SolveIK(model->Get_worldTransform());
	}
}

void HumanoidFootIK::DrawGUI()
{
	ImGui::DragFloat("Ray Up", &rayUp, 0.01f, 0.0f, 3.0f);
	ImGui::DragFloat("Ray Down", &rayDown, 0.01f, 0.0f, 5.0f);
	ImGuiToolKit::DragPosFloat("Contact Offset", &contactOffset, 0.001f, 0.0f, 0.2f);
	ImGuiToolKit::DragPosFloat("Visual Hip Offset Y", &visualHipOffsetY, 0.01f, -1.0f, 1.0f);
	ImGuiToolKit::DragPosFloat("Min Hip Offset Y", &minHipOffsetY, 0.01f, -1.0f, 0.0f);
	ImGuiToolKit::DragPosFloat("Max Hip Offset Y", &maxHipOffsetY, 0.01f, -1.0f, 1.0f);
}

void HumanoidFootIK::SetRay(float up, float down, float contactOffset)
{
	rayUp = up;
	rayDown = down;
	this->contactOffset = contactOffset;
}

void HumanoidFootIK::SetHipOffsetLimit(float minOffsetY, float maxOffsetY)
{
	minHipOffsetY = minOffsetY;
	maxHipOffsetY = maxOffsetY;
}

bool HumanoidFootIK::ShouldUseIK() const
{
	if (!animator) return true;

	if (model && model->Get_vmdlIKSettings().type == 1)
		return GetVmdlFootWeight(0) > 0.001f || GetVmdlFootWeight(1) > 0.001f;
	return animator->GetCurrentStateName(0) == activeStateName;
}

float HumanoidFootIK::GetVmdlFootWeight(int footIndex) const
{
	if (!model || !animator) return 1.0f;

	if (model->Get_vmdlIKSettings().type != 1) return 1.0f;

	return model->EvaluateFootIKWeight(
		animator->GetCurrentAnimationIndex(), animator->GetCurrentAnimationTime(), footIndex);
}

void HumanoidFootIK::GetRaySettings(int footIndex, Vector3& startOffset, float& length, Vector3& syncOffset) const
{
	startOffset = Vector3(0.0f, rayUp, 0.0f);
	length = rayUp + rayDown;
	syncOffset = Vector3::Zero;
	if (!model) return;

	const auto& settings = model->Get_vmdlIKRaySettings();
	if (footIndex < 0 || footIndex >= static_cast<int>(settings.size())) return;

	const auto& ray = settings[footIndex];
	if (!ray.custom) return;

	startOffset = ray.startOffset;
	length = ray.length;
	syncOffset = ray.syncOffset;
}

void HumanoidFootIK::ApplyHipOffset(const Vector3& baseHipLocalPosition)
{
	float targetOffsetY = 0.0f;
	float highestFootOffsetY = 0.0f;

	if (footIK_L && footIK_L->Is_ikEnabled() && footIK_L->HasGroundContact())
	{
		const float footOffsetY = footIK_L->Get_groundOffsetY();

		targetOffsetY = min(targetOffsetY, footOffsetY);
		highestFootOffsetY = max(highestFootOffsetY, footOffsetY);
	}

	if (footIK_R && footIK_R->Is_ikEnabled() && footIK_R->HasGroundContact())
	{
		const float footOffsetY = footIK_R->Get_groundOffsetY();

		targetOffsetY = min(targetOffsetY, footOffsetY);
		highestFootOffsetY = max(highestFootOffsetY, footOffsetY);
	}

	if (highestFootOffsetY > 0.0f)
	{
		targetOffsetY = min(targetOffsetY, -highestFootOffsetY);
	}

	targetOffsetY = std::clamp(targetOffsetY, minHipOffsetY, maxHipOffsetY);

	const float t = model->Get_vmdlMultiLegIKSettings().InterpolationRate(14.0f, Game::Time::deltaTime);

	visualHipOffsetY += (targetOffsetY - visualHipOffsetY) * t;

	if (hipNodeIndex >= 0)
	{
		const Vector3 localHipOffset = model->GetUnscaledAttachmentVector(Vector3(0.0f, visualHipOffsetY, 0.0f));
		model->Get_nodes()[hipNodeIndex].position = baseHipLocalPosition + localHipOffset;
	}

	model->UpdateTransform(model->Get_worldTransform());
}

void HumanoidFootIK::ResetHipOffset(const Vector3& baseHipLocalPosition)
{
	visualHipOffsetY = 0.0f;

	if (hipNodeIndex >= 0)
	{
		model->Get_nodes()[hipNodeIndex].position = baseHipLocalPosition;
	}

	model->UpdateTransform(model->Get_worldTransform());
}
