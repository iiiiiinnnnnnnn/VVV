#pragma once

#include "Application/Time/Clock.h"
#include "Core/Object/Component.h"
#include "Rendering/Core/PBRRenderParams.h"

class VMDLModel;

// モデルのポーズを取得して残像を描画する
// 各残像は描画リソースとポーズデータだけ保持
class AfterimageComponent : public Component
{
public:
	AfterimageComponent(Object* owner, std::shared_ptr<VMDLModel> sourceModel);

	const char* GetDebugName() const override { return ICON_FA_IMAGES " 残像"; }
	void OnLateUpdate() override;
	void OnRender(const RenderContext& rc) override;
	void OnDrawGUI() override;

	void Play();
	void Play(float duration);
	void Clear();

private:
	struct Afterimage
	{
		std::shared_ptr<VMDLModel> model;
		PBRRenderParams renderParams;
		Stopwatch age;
	};

	void CapturePose();
	void UpdateRenderParams(Afterimage& afterimage) const;

	std::shared_ptr<VMDLModel> sourceModel;
	std::vector<Afterimage> afterimages;

	Countdown captureTimeRemaining{0.0f};
	Countdown captureTimer{0.0f};

	float captureDuration = 0.22f;
	float captureInterval = 0.045f;
	float lifetime = 0.5f;
	float maxOpacity = 0.28f;
	float emissiveIntensity = 4.0f;
	int maxAfterimages = 16;
};
