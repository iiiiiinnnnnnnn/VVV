#pragma once

#include <ImBynder/ImBynder.h>

#include "Actor.h"

class Animator;

class DummyAracore : public Actor
{
  public:
	DummyAracore(const Transform& transform = {});
	~DummyAracore() override;

  protected:
	void OnAwake() override;
	void OnDrawGUI() override;

  private:
	Animator* animator = nullptr;
	ImGui::bynder_ptr<float> poseProgress = ImGui::make_bynder(this, "タイトル/アラコアのポーズ位置", 0.690f);
	float animationLength = 0.0f;
};
