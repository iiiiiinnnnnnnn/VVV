#pragma once

#include "Core/Foundation/Property.h"

#include <chrono>
#include <cmath>
#include <limits>

#include "GameTime.h"

class Countdown
{
public:
	Countdown(float seconds = 0.0f) { Reset(seconds); }

	void Start(float seconds) { Reset(seconds); }
	void Stop() { remaining = 0.0f; }

	bool Update(float deltaTime = Game::Time::deltaTime)
	{
		if (!Is_running() || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return false;

		const float step = deltaTime >= remaining ? remaining : deltaTime;
		elapsed += step;
		remaining -= step;

		return !Is_running();
	}

	void Extend(float seconds)
	{
		if (std::isfinite(seconds) && seconds > remaining) Reset(seconds);
	}

	void Reset() { remaining = duration; elapsed = 0.0f; }
	void Reset(float seconds)
	{
		duration = std::isfinite(seconds) && seconds > 0.0f ? seconds : 0.0f;
		Reset();
	}

	GETTER(elapsed)
	GETTER(remaining)
	GETTER(duration)

	bool Is_running() const { return remaining > 0.0f; }

private:
	float duration = 0.0f;
	float remaining = 0.0f;
	float elapsed = 0.0f;
};

class IntervalTimer
{
public:
	IntervalTimer(float seconds = 1.0f) { Reset(seconds); }
	void Start(float seconds) { Reset(seconds); }

	bool Tick(float deltaTime = Game::Time::deltaTime) { return TickCount(deltaTime) > 0; }

	std::size_t TickCount(float deltaTime = Game::Time::deltaTime)
	{
		if (!running || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return 0;

		const double rest = static_cast<double>(remaining) - deltaTime;
		if (rest > 0.0)
		{
			remaining = static_cast<float>(rest);
			return 0;
		}

		remaining = static_cast<float>(interval + std::fmod(rest, interval));

		const double count = 1.0 + std::floor(-rest / interval);
		constexpr auto maximum = std::numeric_limits<std::size_t>::max();

		return count >= static_cast<double>(maximum) ? maximum : static_cast<std::size_t>(count);
	}

	void Stop() { remaining = 0.0f; running = false; }

	void Reset() { remaining = interval; running = interval > 0.0f; }
	void Reset(float seconds)
	{
		interval = std::isfinite(seconds) && seconds > 0.0f ? seconds : 0.0f;
		Reset();
	}

	GETTER(remaining)
	GETTER(interval)
	IS(running)

private:
	float interval = 1.0f;
	float remaining = 1.0f;
	bool running = true;
};

class Stopwatch
{
public:
	Stopwatch() = default;

	void Start()
	{
		if (running) return;

		lastTime = Clock::now();
		running = true;
	}

	// ゲーム内の経過時間を加算
	void Advance(float seconds = Game::Time::deltaTime)
	{
		if (running && std::isfinite(seconds) && seconds > 0.0f) elapsed += seconds;
	}

	// 実時間からフレーム間隔を計測
	void Tick()
	{
		if (!running) { deltaTime = 0.0; return; }

		const auto now = Clock::now();
		deltaTime = std::chrono::duration<double>(now - lastTime).count();
		lastTime = now;
		elapsed += deltaTime;
	}

	void Stop()
	{
		running = false;
		deltaTime = 0.0;
	}

	void Reset()
	{
		elapsed = 0.0;
		deltaTime = 0.0;
		lastTime = Clock::now();
		running = true;
	}

	float Get_elapsed() const { return static_cast<float>(elapsed); }
	float GetDeltaTime() const { return static_cast<float>(deltaTime); }
	IS(running)

private:
	using Clock = std::chrono::steady_clock;
	Clock::time_point lastTime = Clock::now();
	double elapsed = 0.0;
	double deltaTime = 0.0;
	bool running = true;
};