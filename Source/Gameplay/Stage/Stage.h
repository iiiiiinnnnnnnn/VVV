#pragma once

#include "Core/Foundation/Property.h"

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
	void Update() override;
	void Render(const RenderContext& rc) override;

	virtual void RenderEffects(const RenderContext& rc)
	{
	}

	bool LoadVSTG(const std::string& path);

	virtual bool ShouldLoadStageProp(const std::string& path) const
	{
		return true;
	}

	GETTER_ADDRESS(transform)

	// カメラ
	Camera* GetActiveCamera();
	const Camera* GetActiveCamera() const;
	bool SetCameraPriority(Camera* camera, int priority);
	bool PromoteCamera(Camera* camera);
	CameraController* GetActiveCameraController() const;
	CameraController* GetCameraController(Camera* camera) const;
	Actor* GetDefaultCameraActor()
	{
		return defaultCameraActor.get();
	}
	const Actor* GetDefaultCameraActor() const
	{
		return defaultCameraActor.get();
	}
	GETTER(debugCamera)

	GETTER_MUTABLE(lightManager)
	GETTER_MUTABLE(actorManager)
	ParticleSystem* GetParticleSystem()
	{
		return particleSystem.get();
	}
	GETTER(vstgError)

private:
	std::vector<Camera*> GetCameras() const;
	void NormalizeCameraPriorities();
	bool IsCameraRegistered(Camera* camera) const;

protected:
	Transform transform;
	std::shared_ptr<Actor> defaultCameraActor;
	Camera* debugCamera = nullptr;

	ActorManager actorManager;
	LightManager lightManager;
	std::unique_ptr<ParticleSystem> particleSystem;
	std::string vstgError;
};
