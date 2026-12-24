#pragma once

#include <ImBynder/ImBynder.h>

#include "Physics/Core/CollidersDef.h"

// コライダーの摩擦と反発をインスペクタに出す
struct PhysicsMaterialViews
{
	PhysicsMaterialViews(void* owner, PxMaterial* const& material)
		: staticFriction(owner, "Material/Static Friction", [&material] { return material->getStaticFriction(); },
			  [&material](float value) { material->setStaticFriction(value); }, true, ImGui::FlagType::standard, Range()),
		  dynamicFriction(owner, "Material/Dynamic Friction", [&material] { return material->getDynamicFriction(); },
			  [&material](float value) { material->setDynamicFriction(value); }, true, ImGui::FlagType::standard, Range()),
		  restitution(owner, "Material/Restitution", [&material] { return material->getRestitution(); },
			  [&material](float value) { material->setRestitution(value); }, true, ImGui::FlagType::standard, Range())
	{
	}

private:
	static ImGui::bynder_option Range()
	{
		return {.speed = 0.01f, .min = 0.0f, .max = 1.0f};
	}

	ImGui::bynder_view<float> staticFriction;
	ImGui::bynder_view<float> dynamicFriction;
	ImGui::bynder_view<float> restitution;
};
