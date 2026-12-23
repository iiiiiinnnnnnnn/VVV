#pragma once
#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"

// 実時間でスローや停止の長さを管理する
// 要求が重なったら、最も遅い速度を使う
class TimeScaleController
{
  public:
	// 速度は0〜1で指定し、0で停止する
	static void Request(float duration, float scale = 0.0f);
	static void Update();
	static void CancelAll();

	static bool IsPlaying()
	{
		return !effects.empty();
	}
	GETTER_STATIC(appliedScale)

  private:
	struct Effect
	{
		Countdown remaining{0.0f};
		float scale = 1.0f;
	};

	static void ApplyStrongestEffect();

	inline static std::vector<Effect> effects;
	inline static float baseScale = 1.0f;
	inline static float appliedScale = 1.0f;
};
