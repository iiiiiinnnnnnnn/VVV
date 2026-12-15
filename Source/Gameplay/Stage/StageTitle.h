#pragma once

#include "Stage.h"

class Player;
class StageLoader;

class StageTitle : public Stage
{
  public:
	void OnAwake() override;
	void OnUpdate() override;

	bool ShouldLoadStageProp(const std::string& path) const override;

	float nowCameraRotOffset = 0.0f;
	bool minusCameraRotOffset = false;
	const Vector2 cameraOffsetMinMaxDeg = {-5.0f, 5.0f};

	StageLoader* stageLoader = nullptr;

	Quaternion spawnCameraRot = Quaternion::Identity;
};
