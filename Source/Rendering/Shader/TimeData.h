#pragma once

#include "Application/Time/GameTime.h"
#include <cstdint>

struct TimeData
{
	float scale;			 // 時間のスケール
	float time;				 // 起動してからの経過時間
	float unscaledTime;
	float deltaTime;		 // 前フレームからの経過時間
	float unscaledDeltaTime; // 時間スケールの影響を受けない経過時間
	std::uint32_t paused;
	float padding[2];

	static TimeData createFromGameTime()
	{
		return {
			Game::Time::scale,
			Game::Time::time,
			Game::Time::unscaledTime,
			Game::Time::deltaTime,
			Game::Time::unscaledDeltaTime,
			Game::Time::paused ? 1u : 0u,
			{}};
	}
};