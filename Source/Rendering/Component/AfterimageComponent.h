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

	// インスペクタ
	ImGui::bynder_view<float> captureDurationView{this, "録画長さ", captureDuration, true, ImGui::FlagType::seconds, {.speed = 0.01f, .min = 0.01f, .max = 1.0f}};
	ImGui::bynder_view<float> captureIntervalView{this, "録画感覚", captureInterval, true, ImGui::FlagType::seconds, {.speed = 0.005f, .min = 0.01f, .max = 0.25f}};
	ImGui::bynder_view<float> lifetimeView{this, "寿命", lifetime, true, ImGui::FlagType::_2_seconds, {.speed = 0.01f, .min = 0.05f, .max = 2.0f}};
	ImGui::bynder_view<float> maxOpacityView{this, "最大透過度", maxOpacity, true, ImGui::FlagType::_1_percent, {.speed = 0.01f, .min = 0.01f, .max = 0.98f}};
	ImGui::bynder_view<float> emissiveView{this, "発光強度", emissiveIntensity, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = 20.0f}};
	ImGui::bynder_view<int> maxAfterimagesView{this, "最大生成数", maxAfterimages, true, ImGui::FlagType::standard, {.speed = 1.0f, .min = 1, .max = 32}};
	ImGui::bynder_button playButton{this, "再生", [this] { Play(); }};
	ImGui::bynder_button clearButton{this, "クリア", [this] { Clear(); }};
	ImGui::bynder_text countText{this, "有効", [this] { return std::format("{}", afterimages.size()); }};
};
