#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Gameplay/Camera/Camera.h"
#include "Application/Time/GameTime.h"

class CameraEffectController
{
  public:
	static void Request(float duration, float intensity);
	static void RequestFovOffset(float duration, float offsetDegrees)
	{
		if (duration <= 0.0f) return;
		fovTimer.Extend(duration);
		fovDuration = std::max(fovDuration, duration);
		fovOffsetDegrees = std::max(fovOffsetDegrees, offsetDegrees);
	}

	// 三人称カメラから毎フレーム更新する
	// 値が正なら画角を広げる
	static float UpdateFovOffset()
	{
		if (fovTimer.Get_remaining() <= 0.0f && currentFovOffsetDegrees <= 0.0f) return 0.0f;

		const float deltaTime = std::max(Game::Time::unscaledDeltaTime, 0.0f);
		fovTimer.Update(deltaTime);

		// 画角を広げてから元に戻す
		// 再要求時は現在の画角を保ち、時間だけ延長する
		const bool expanding = fovDuration > 0.0f && fovTimer.Get_remaining() > fovDuration * 0.55f;
		const float target = expanding ? fovOffsetDegrees : 0.0f;
		const float response = expanding ? 18.0f : 10.0f;
		const float blend = 1.0f - expf(-response * deltaTime);
		currentFovOffsetDegrees += (target - currentFovOffsetDegrees) * blend;

		if (fovTimer.Get_remaining() <= 0.0f && currentFovOffsetDegrees < 0.01f)
		{
			fovDuration = 0.0f;
			fovOffsetDegrees = 0.0f;
			currentFovOffsetDegrees = 0.0f;
		}
		return currentFovOffsetDegrees;
	}

	static void Update(Camera& camera, const Vector3& eye, const Vector3& focus, const Vector3& up = {0, 1, 0});

	IS(isPlaying)

  private:
	inline static bool isPlaying = false;
	inline static Countdown timer{0.0f};
	inline static float maxIntensity = 0.0f;
	inline static Countdown fovTimer{0.0f};
	inline static float fovDuration = 0.0f;
	inline static float fovOffsetDegrees = 0.0f;
	inline static float currentFovOffsetDegrees = 0.0f;
};
