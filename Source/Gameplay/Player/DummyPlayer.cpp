#include "DummyPlayer.h"

DummyPlayer::DummyPlayer() : Entity("DummyPlayer", "DummyPlayer", true, Transform(), 100.0f, 100.0f)
{}

void DummyPlayer::OnAwake()
{
	vmdl = AddComponent<VMDL>("Player/CombatGirls_Sword_Shield", false);
	vmdl->Awake();
	vmdl->GetRenderer()->SetSoundEnabled(false);
	vmdl->GetRenderer()->SetPresentationEnabled(false);
	vmdl->SetModelYawOffset(RAD(180.0f));

	const auto& model = vmdl->GetSharedModel();
	const int animationIndex = model->GetAnimationIndex("SS_Sp_Skill1");
	if (animationIndex < 0) return;

	anim = AddComponent<Animator>(model);
	const int layer = anim->AddLayer("TitlePose");
	const int state = anim->AddState(layer, "SS_Sp_Skill1", animationIndex, false, 0.0f);
	anim->SetDefaultState(layer, state);
	anim->SetRootMotion("root");
	anim->SetCurrentAnimationTime(model->GetAnimations()[animationIndex].secondsLength * 0.461f);
	anim->Update();
	vmdl->UpdateTransform(transform.GetMatrix());
	vmdl->BuildFootIK(anim);
}

DummyPlayer::~DummyPlayer()
{
	Uninit();
}
