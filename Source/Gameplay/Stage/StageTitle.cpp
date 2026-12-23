#include "StageTitle.h"
#include "Core/Foundation/Console.h"

#include "Resource/ResourcePath.h"
#include "Rendering/Core/Graphics.h"
#include "Application/Time/GameTime.h"
#include "Component/StageLoader.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Actor/Aracore.h"

void StageTitle::OnAwake()
{
	if (!LoadVSTG("cave_title")) Console::LogThrow("ステージの読み込みに失敗しました");

	Camera* camera = GetDefaultCameraActor()->GetComponent<Camera>();
	const Vector3 eye{8.234f, 2.013f, 3.146f};
	spawnCameraRot = Quaternion::CreateFromYawPitchRoll(RAD(-78.481f), RAD(2.259f), 0.0f);
	camera->SetLookAt(eye, eye + Vector3::Transform(Vector3::UnitZ, spawnCameraRot), Vector3::Up);
	camera->SetPerspectiveFov(RAD(93.0f), Game::Graphics::ScreenWidth / Game::Graphics::ScreenHeight, 0.1f, 1000.0f);
}

void StageTitle::OnUpdate()
{
	const float target = minusCameraRotOffset ? cameraOffsetMinMaxDeg.x : cameraOffsetMinMaxDeg.y;
	const float blend = std::clamp(0.05f * Game::Time::unscaledDeltaTime, 0.0f, 1.0f);
	nowCameraRotOffset = std::lerp(nowCameraRotOffset, target, blend);
	if (std::abs(nowCameraRotOffset - target) <= 0.1f)
	{
		nowCameraRotOffset = target;
		minusCameraRotOffset = !minusCameraRotOffset;
	}

	GetDefaultCameraActor()->transform.rotation =
		spawnCameraRot * Quaternion::CreateFromYawPitchRoll(RAD(nowCameraRotOffset), 0.0f, 0.0f);
}

bool StageTitle::ShouldLoadStageProp(const std::string& path) const
{
	const std::string name = ResourcePath::Text(ResourcePath::Path(path).stem());

	return name == "Crystal" || name == "RigidRock" || name.rfind("Rock", 0) == 0;
}
