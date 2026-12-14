#include "StageTitle.h"
#include "Rendering/Core/Graphics.h"

#include <filesystem>
#include "Component/StageLoader.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Actor/Aracore.h"

void StageTitle::OnAwake()
{
	if (!LoadVSTG("cave_title"))
		throw std::runtime_error("Failed to load stage");

	Camera* camera = GetDefaultCameraActor()->GetComponent<Camera>();
	const Vector3 eye{8.234f, 2.013f, 3.146f};
	const Quaternion rotation = Quaternion::CreateFromYawPitchRoll(RAD(-78.481f), RAD(2.259f), 0.0f);
	camera->SetLookAt(eye, eye + Vector3::Transform(Vector3::UnitZ, rotation), Vector3::Up);
	camera->SetPerspectiveFov(RAD(93.0f), Game::Graphics::ScreenWidth / Game::Graphics::ScreenHeight, 0.1f, 1000.0f);
}

bool StageTitle::ShouldLoadStageProp(const std::string& path) const
{
	const std::string name = std::filesystem::path(path).stem().string();
	return name == "Crystal" || name == "RigidRock" || name.rfind("Rock", 0) == 0;
}
