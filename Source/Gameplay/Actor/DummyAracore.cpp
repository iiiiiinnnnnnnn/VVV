#include "DummyAracore.h"

#include "Animation/Animator.h"
#include "Rendering/Component/VMDL.h"

DummyAracore::DummyAracore(const Transform& transform) : Actor("DummyAracore", "DummyAracore", true, transform)
{
}

DummyAracore::~DummyAracore()
{
	Uninit();
}

void DummyAracore::OnAwake()
{
	auto* vmdl = AddComponent<VMDL>("Aracore", false);
	vmdl->Awake();
	vmdl->Get_renderer()->Set_soundEnabled(false);
	vmdl->Get_renderer()->Set_presentationEnabled(false);
	vmdl->SetModelYawOffset(DirectX::XM_PI);

	const auto& model = vmdl->Get_sharedModel();
	animator = AddComponent<Animator>(model);
	animator->Load("Aracore");
	if (!animator->PlayState("Threat")) return;

	const int animationIndex = animator->GetCurrentAnimationIndex();
	if (animationIndex < 0 || animationIndex >= static_cast<int>(model->Get_animations().size())) return;

	animationLength = model->Get_animations()[animationIndex].secondsLength;

	// ポーズ表示だけに使うため、戦闘処理や遷移を外す
	animator->ClearAll();

	const int layer = animator->AddLayer("TitlePose");
	const int state = animator->AddState(layer, "Threat", animationIndex, false, 0.0f);
	animator->SetDefaultState(layer, state);
	animator->SetRootMotion("Box01", false);
	animator->SetCurrentAnimationTime(animationLength * poseProgress.get());
	animator->Update();
	vmdl->UpdateTransform(transform.GetMatrix());
	vmdl->BuildFootIK(animator);
}

void DummyAracore::OnDrawGUI()
{
	ImBynder::Manager::DrawOwner(this);
	poseProgress = std::clamp(poseProgress.get(), 0.0f, 1.0f);
	if (animator) animator->SetCurrentAnimationTime(animationLength * poseProgress.get());
}
