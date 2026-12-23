#include "Stage.h"
#include "Gameplay/Scene/SceneManager.h"

#include <ProfileKit/ProfileKit.h>

#include "Gameplay/Camera/FreeCameraController.h"
#include "Gameplay/Stage/Component/StageLoader.h"
#include "Rendering/Component/Terrain.h"
#include "Physics/Collider/TerrainMeshCollider.h"
#include "Physics/Navigation/NavMeshActor.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "Resource/ResourceManager.h"
#include "Resource/VSTG.h"
#include "Resource/ResourcePath.h"

Stage::Stage()
{
	defaultCameraActor = std::make_shared<Actor>("Stage Camera");
	defaultCameraActor->AddComponent<Camera>();
	actorManager.Register(defaultCameraActor);

	auto debugCameraActor = std::make_shared<Actor>("Debug Camera");
	debugCamera = debugCameraActor->AddComponent<Camera>(100);
	FreeCameraController* controller = debugCameraActor->AddComponent<FreeCameraController>();
	debugCamera->Set_active(false);
	controller->Set_active(false);
	actorManager.Register(debugCameraActor);
	actorManager.FlushPendingActors();
}

bool Stage::LoadVSTG(const std::string& path)
{
	PROFILE_FUNCTION();
	VSTG data;
	const std::string resolvedPath = ResourceManager::Instance().ResolvePath(
		ResourceManager::Instance().ResolveResourcePath(path, ResourceManager::ResourceType::Stage));
	if (!data.Load(resolvedPath))
	{
		vstgError = data.Get_error();

		return false;
	}

	auto* rigidbody = AddComponent<RigidbodyStatic>();
	auto* terrain = AddComponent<Terrain>();
	auto* navMesh = AddComponent<NavMeshActor>();
	auto* loader = AddComponent<StageLoader>(this, std::string("{}"), true);
	terrain->Awake();
	navMesh->Awake();
	loader->Awake();
	if (!data.Apply(*terrain, *navMesh, *loader, lightManager))
	{
		vstgError = "VSTG content could not be applied.";

		return false;
	}

	AddComponent<TerrainMeshCollider>(Layers::Get("Terrain"), rigidbody);
	vstgError.clear();

	return true;
}

void Stage::Awake()
{
	SceneManager::ContextScope context(SceneManager::Instance().GetCurrentScene(), this);
	Object::Awake();
}
