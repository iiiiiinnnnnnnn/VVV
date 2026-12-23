#include "Water.h"

Water::Water(const Transform& transform, const WaterRenderer::Settings& settings)
	: Actor("ワールド水面", "WorldWater", true, transform), settings(settings)
{
}

Water::~Water()
{
	Uninit();
}

void Water::OnAwake()
{
	renderer = AddComponent<WaterRenderer>();
	renderer->Set_settings(settings);
}

void Water::ApplySettings(bool enabled, const Transform& transform, const WaterRenderer::Settings& settings)
{
	this->transform = transform;
	Set_active(enabled);
	this->settings = settings;

	if (renderer)
	{
		renderer->Set_settings(settings);
	}
}
