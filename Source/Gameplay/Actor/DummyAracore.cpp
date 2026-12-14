#include "DummyAracore.h"

#include <imgui.h>
#include "Animation/Animator.h"
#include "Rendering/Component/VMDL.h"

DummyAracore::DummyAracore(const Transform& transform)
	: Actor("DummyAracore", "DummyAracore", true, transform)
{}

DummyAracore::~DummyAracore()
{
	Uninit();
}

void DummyAracore::OnAwake()
{
	auto* vmdl = AddComponent<VMDL>("Aracore", false);
	vmdl->Awake();
	vmdl->GetRenderer()->SetSoundEnabled(false);
	vmdl->GetRenderer()->SetPresentationEnabled(false);
	vmdl->SetModelYawOffset(DirectX::XM_PI);

	const auto& model = vmdl->GetSharedModel();
	animator = AddComponent<Animator>(model);
	animator->Load("Aracore");
	if (!animator->PlayState("Threat")) return;
	const int animationIndex = animator->GetCurrentAnimationIndex();
	if (animationIndex < 0 || animationIndex >= static_cast<int>(model->GetAnimations().size())) return;
	animationLength = model->GetAnimations()[animationIndex].secondsLength;

	// A single frozen state has no combat callbacks or outgoing transitions.
	animator->ClearAll();
	const int layer = animator->AddLayer("TitlePose");
	const int state = animator->AddState(layer, "Threat", animationIndex, false, 0.0f);
	animator->SetDefaultState(layer, state);
	animator->SetRootMotion("Box01", false);
	animator->SetCurrentAnimationTime(animationLength * poseProgress);
	animator->Update();
	vmdl->UpdateTransform(transform.GetMatrix());
	vmdl->BuildFootIK(animator);
}

void DummyAracore::OnDrawGUI()
{
	if (!animator) return;
	if (ImGui::SliderFloat("Threat pose (0-1)", &poseProgress, 0.0f, 1.0f, "%.3f"))
		animator->SetCurrentAnimationTime(animationLength * poseProgress);
}
