#pragma once

#include "Core/Foundation/Property.h"
#include <ProfileKit/ProfileKit.h>

#include "Core/Object/Object.h"
#include "Core/Object/Transform.h"
#include "Gameplay/Actor/ActorManager.h"
#include "Rendering/Lighting/LightManager.h"
#include "Gameplay/Camera/Camera.h"
#include "Gameplay/Camera/CameraController.h"
#include "Rendering/Effect/ParticleSystem.h"

class Stage : public Object
{
  public:
	Stage();
	void Awake() override;

	void Update() override
	{
		PROFILE_FUNCTION();
		Object::Update();
		actorManager.Update();
		NormalizeCameraPriorities();
		lightManager.Update();
	}

	void Render(const RenderContext& rc) override
	{
		PROFILE_FUNCTION();
		Object::Render(rc);
		actorManager.Render(rc);
	}

	virtual void RenderEffects(const RenderContext& rc)
	{
	}

	Transform* Get_transform()
	{
		return &transform;
	}
	const Transform* Get_transform() const
	{
		return &transform;
	}

	Camera* GetActiveCamera()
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

	const Camera* GetActiveCamera() const
	{
		return const_cast<Stage*>(this)->GetActiveCamera();
	}

	bool SetCameraPriority(Camera* camera, int priority)
	{
		if (!IsCameraRegistered(camera)) return false;

		camera->SetPriority(priority);
		NormalizeCameraPriorities();
		return true;
	}

	bool PromoteCamera(Camera* camera)
	{
		if (!IsCameraRegistered(camera)) return false;

		int highestPriority = -1;
		for (Camera* current : GetCameras()) highestPriority = std::max(highestPriority, current->Get_priority());

		return SetCameraPriority(camera, highestPriority + 1);
	}

	GETTER(debugCamera)

	CameraController* GetActiveCameraController() const
	{
		Camera* camera = const_cast<Stage*>(this)->GetActiveCamera();
		return GetCameraController(camera);
	}

	CameraController* GetCameraController(Camera* camera) const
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

	Actor* GetDefaultCameraActor()
	{
		return defaultCameraActor.get();
	}
	const Actor* GetDefaultCameraActor() const
	{
		return defaultCameraActor.get();
	}

  private:
	std::vector<Camera*> GetCameras() const
	{
		std::vector<Camera*> cameras;
		for (Actor* actor : actorManager.GetActors())
		{
			if (Camera* camera = actor->GetComponent<Camera>()) cameras.push_back(camera);
		}

		return cameras;
	}

	void NormalizeCameraPriorities()
	{
		std::vector<Camera*> cameras = GetCameras();
		std::stable_sort(cameras.begin(), cameras.end(), [](Camera* left, Camera* right) {
			return left->Get_normalizedPriority() < right->Get_normalizedPriority();
		});

		for (Camera* camera : GetCameras())
		{
			if (!camera->HasPriorityChange()) continue;

			auto position = std::find(cameras.begin(), cameras.end(), camera);
			cameras.erase(position);

			int insertIndex = camera->Get_priority();
			if (insertIndex < 0) insertIndex = 0;
			if (insertIndex > static_cast<int>(cameras.size())) insertIndex = static_cast<int>(cameras.size());

			cameras.insert(cameras.begin() + insertIndex, camera);
		}

		for (int i = 0; i < static_cast<int>(cameras.size()); ++i) cameras[i]->SetNormalizedPriority(i);
	}

	bool IsCameraRegistered(Camera* camera) const
	{
		if (defaultCameraActor->GetComponent<Camera>() == camera) return true;

		for (Actor* actor : actorManager.GetActors())
			if (actor->GetComponent<Camera>() == camera) return true;

		return false;
	}

  public:
	GETTER_MUTABLE(lightManager)

	GETTER_MUTABLE(actorManager)

	ParticleSystem* GetParticleSystem()
	{
		return particleSystem.get();
	}
	virtual bool ShouldLoadStageProp(const std::string& path) const
	{
		return true;
	}
	bool LoadVSTG(const std::string& path);
	GETTER(vstgError)

  protected:
	Transform transform;
	std::shared_ptr<Actor> defaultCameraActor;
	Camera* debugCamera = nullptr;

	ActorManager actorManager;
	LightManager lightManager;
	std::unique_ptr<ParticleSystem> particleSystem;
	std::string vstgError;
};
