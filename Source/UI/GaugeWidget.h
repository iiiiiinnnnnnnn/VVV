#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "DissolveWidget.h"

class SpriteRendererComponent;

class GaugeWidget : public DissolveWidget
{
public:
	GaugeWidget(const std::string& name, const std::string& maskPath = "Resources/UI/dissolve_animation.png", bool revealOnStart = true);

	void OnAwake() override;
	void Render(const RenderContext& rc) override;
	
	// 値は0〜1。SetValueは補間し、SetValueImmediateは即時反映する。
	void SetValue(float ratio);
	void SetValueImmediate(float ratio);
	GETTER(targetValue)
	GETTER(displayedValue)

	// 非表示中も更新を続け、ディゾルブだけを切り替える
	void SetVisibility(bool visible) { targetDissolve = visible ? 0.0f : 1.0f; }
	void SetFillRect(const Vector2& position, const Vector2& size);

	IS(dragging)

protected:
	void OnUpdate() override;
	void OnDrawGUI() override;

	SpriteRendererComponent* frameSprite = nullptr;
	SpriteRendererComponent* backgroundSprite = nullptr;
	SpriteRendererComponent* damageSprite = nullptr;
	SpriteRendererComponent* fillSprite = nullptr;
	Vector2 fillPosition = {135.0f / 2036.0f, 52.0f / 221.0f};
	Vector2 fillSize = {1766.0f / 2036.0f, 103.0f / 221.0f};
	Color normalColor = Color(0.137f, 0.624f, 0.373f);
	Color backgroundColor = Color(0.071f, 0.0f, 0.0f);
	float targetDissolve = 0.0f;
	float revealDuration = 0.3f;
	float targetValue = 1.0f;
	float displayedValue = 1.0f;
	float smoothingSpeed = 5.5f;
	bool damageTrailEnabled = true;
	float damageTrailValue = 1.0f;
	float damageTrailDelay = 0.367f;
	Countdown damageTrailTimer{0.0f};
	float damageTrailSpeed = 0.411f;
	Color damageTrailColor = Color(1.0f, 0, 0, 0.1764f);
	std::function<void(float)> onValueChanged; // 変更通知
	bool dragging = false;

public:
	SETTER(smoothingSpeed)
	SETTER(damageTrailColor)
	SETTER(damageTrailEnabled)
	SETTER_VALUE(revealDuration, std::max(value, 0.0f))
	SETTER_VALUE(onValueChanged, std::move(value))
};
