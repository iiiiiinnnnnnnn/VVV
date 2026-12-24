#pragma once

#include "Actor.h"
#include "Rendering/Renderer/WaterRenderer.h"

class Water : public Actor
{
public:
	Water(const Transform& transform, const WaterRenderer::Settings& settings);
	~Water() override;

	void ApplySettings(bool enabled, const Transform& transform, const WaterRenderer::Settings& settings);

private:
	void OnAwake() override;

	WaterRenderer::Settings settings;
	WaterRenderer* renderer = nullptr;
};
