#include "GameTime.h"

namespace Game
{
float Time::time = 0.0f;
float Time::unscaledTime = 0.0f;
float Time::scale = 1.0f;
float Time::deltaTime = 0.0f;
float Time::unscaledDeltaTime = 0.0f;
bool Time::paused = false;
} // namespace Game
