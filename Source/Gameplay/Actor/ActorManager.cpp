#include "ActorManager.h"

#include "Gameplay/Scene/SceneManager.h"

ActorManager* ActorManager::GetActive()
{
	auto* stage = SceneManager::Instance().GetCurrentStage();

	return stage ? &stage->Get_actorManager() : nullptr;
}

std::vector<Actor*> ActorManager::GetSearchTargets() const
{
	std::vector<Actor*> result;
	result.reserve(data.size() + pendingActors.size());

	for (const auto& actor : data)
		if (actor && !actor->IsPendingDestroy()) result.push_back(actor.get());

	for (const auto& actor : pendingActors)
		if (actor && !actor->IsPendingDestroy()) result.push_back(actor.get());

	return result;
}
