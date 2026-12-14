#pragma once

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
	float poseProgress = 0.690f;
	float animationLength = 0.0f;
};
