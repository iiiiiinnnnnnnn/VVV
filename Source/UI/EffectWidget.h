#pragma once

#include "Core/Foundation/Property.h"

#include "Widget.h"

class Effect;

class EffectWidget : public Widget
{
  public:
	void OnAwake() override;
	EffectWidget(const std::string& name, const std::string& path, float scale = 1);
	~EffectWidget() override;
	void Play();
	void Stop();
	void Set_useUnscaledTime(bool value);
	void Update() override;

	void SetEffectPath(const std::string& path)
	{
		if (effectPath == path) return;
		effectPath = path;
		effect.reset();
	}
	GETTER(effectPath)

	GETTER(effectScale)

  private:
	struct Playback
	{
		std::shared_ptr<Effect> effect;
		int handle = -1;
	};
	Vector2 GetEffectPosition() const;
	Matrix GetEffectTransform() const;
	std::vector<Playback> playbacks;
	std::shared_ptr<Effect> effect;
	std::string effectPath = "";
	float effectScale = 1.0f;
	bool useUnscaledTime = false;

  public:
	SETTER_VALUE(effectScale, std::max(value, 0.0f))
};
