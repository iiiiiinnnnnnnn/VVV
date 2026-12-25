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

void Stage::Update()
{
	PROFILE_FUNCTION();

	Object::Update();
	actorManager.Update();
	NormalizeCameraPriorities();
	lightManager.Update();
}

void Stage::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();

	Object::Render(rc);
	actorManager.Render(rc);
}

Camera* Stage::GetActiveCamera()
{
	NormalizeCameraPriorities();

	Camera* result = defaultCameraActor->GetComponent<Camera>();
	int priority = result && result->Is_active() ? result->Get_priority() : std::numeric_limits<int>::min();

	for (Actor* actor : actorManager.GetActors())
	{
		Camera* camera = actor->GetComponent<Camera>();
		if (!camera || !camera->Is_active()) continue;
		if (camera->Get_priority() <= priority) continue;

		result = camera;
		priority = camera->Get_priority();
	}

	return result;
}

const Camera* Stage::GetActiveCamera() const
{
	return const_cast<Stage*>(this)->GetActiveCamera();
}

bool Stage::SetCameraPriority(Camera* camera, int priority)
{
	if (!IsCameraRegistered(camera)) return false;

	camera->SetPriority(priority);
	NormalizeCameraPriorities();

	return true;
}

bool Stage::PromoteCamera(Camera* camera)
{
	if (!IsCameraRegistered(camera)) return false;

	int highestPriority = -1;
	for (Camera* current : GetCameras()) highestPriority = std::max(highestPriority, current->Get_priority());

	return SetCameraPriority(camera, highestPriority + 1);
}

CameraController* Stage::GetActiveCameraController() const
{
	Camera* camera = const_cast<Stage*>(this)->GetActiveCamera();

	return GetCameraController(camera);
}

CameraController* Stage::GetCameraController(Camera* camera) const
{
	if (!camera) return nullptr;

	if (defaultCameraActor->GetComponent<Camera>() == camera)
		return defaultCameraActor->GetComponent<CameraController>();

	for (Actor* actor : actorManager.GetActors())
	{
		if (actor->GetComponent<Camera>() != camera) continue;

		return actor->GetComponent<CameraController>();
	}

	return nullptr;
}

std::vector<Camera*> Stage::GetCameras() const
{
	std::vector<Camera*> cameras;

	for (Actor* actor : actorManager.GetActors())
		if (Camera* camera = actor->GetComponent<Camera>()) cameras.push_back(camera);

	return cameras;
}

void Stage::NormalizeCameraPriorities()
{
	std::vector<Camera*> cameras = GetCameras();
	std::stable_sort(cameras.begin(), cameras.end(), [](Camera* left, Camera* right) {
		return left->Get_normalizedPriority() < right->Get_normalizedPriority();
	});

	// 優先度が変更されたカメラを指定の位置に入れ直す
	for (Camera* camera : GetCameras())
	{
		if (!camera->HasPriorityChange()) continue;

		cameras.erase(std::find(cameras.begin(), cameras.end(), camera));

		const int insertIndex = std::clamp(camera->Get_priority(), 0, static_cast<int>(cameras.size()));
		cameras.insert(cameras.begin() + insertIndex, camera);
	}

	for (int i = 0; i < static_cast<int>(cameras.size()); ++i) cameras[i]->SetNormalizedPriority(i);
}

bool Stage::IsCameraRegistered(Camera* camera) const
{
	if (defaultCameraActor->GetComponent<Camera>() == camera) return true;

	for (Actor* actor : actorManager.GetActors())
		if (actor->GetComponent<Camera>() == camera) return true;

	return false;
}
