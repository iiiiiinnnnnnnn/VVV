#pragma once

struct TimeData
{
	float time;				 // 起動してからの経過時間
	float scale;			 // 時間のスケール
	float deltaTime;		 // 前フレームからの経過時間
	float unscaledDeltaTime; // 時間スケールの影響を受けない経過時間
};