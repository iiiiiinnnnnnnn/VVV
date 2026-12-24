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
	this->settings = settings;
	Set_active(enabled);

	if (renderer)
	{
		renderer->Set_settings(settings);
	}
}
