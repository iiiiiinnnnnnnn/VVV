#pragma once

#include <ImBynder/ImBynder.h>

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Stage.h"
#include "Gameplay/Stage/Component/StageLoader.h"
#include "Audio/SoundSystem.h"

class Player;

class Stage01 : public Stage
{
  public:
	void OnAwake() override;
	Stage01(Player* player);
	~Stage01() override;
	void Update() override;
	void OnUpdate() override;
	void RenderEffects(const RenderContext& rc) override;
	void OnDrawGUI() override;

  private:
	// ステージ内の追跡状態をまとめて、戦闘BGMを1つだけ再生する
	class ChaseAudio
	{
	  public:
		bool IsPlaying() const;
		void Update(bool engaged, float life, bool threatening);
		void Stop();
		void DrawGUI();
		GETTER(fadeInSeconds)
		GETTER(fadeOutSeconds)

	  private:
		SoundSystem::VoiceId voiceId = SoundSystem::InvalidVoiceId;
		float volume = 0.0f;
		float retryRemaining = 0.0f;
		ImGui::bynder_ptr<float> fadeInSeconds = ImGui::make_bynder(this, "ステージ/追跡BGM/大きくなる時間", 1.0f);
		ImGui::bynder_ptr<float> fadeOutSeconds = ImGui::make_bynder(this, "ステージ/追跡BGM/小さくなる時間", 1.5f);

	  public:
		SETTER(fadeInSeconds)
		SETTER(fadeOutSeconds)
	};

	void NormalizeParameters();
	void SpawnFogParticle();
	void UpdateAmbientBgm();

	Player* player = nullptr;
	StageLoader* stageLoader = nullptr;
	std::unique_ptr<ParticleSystem> fogParticleSystem;
	IntervalTimer fogSpawnTimer{1.0f};
	ImGui::bynder_ptr<float> fogSpawnRate = ImGui::make_bynder(this, "ステージ/霧/発生頻度", 12.0f);
	ImGui::bynder_ptr<float> fogAreaHalfWidth = ImGui::make_bynder(this, "ステージ/霧/発生範囲の横半径", 35.0f);
	ImGui::bynder_ptr<float> fogAreaHalfDepth = ImGui::make_bynder(this, "ステージ/霧/発生範囲の奥行き半径", 35.0f);
	ImGui::bynder_ptr<float> fogMinHeight = ImGui::make_bynder(this, "ステージ/霧/最低高度", 0.15f);
	ImGui::bynder_ptr<float> fogMaxHeight = ImGui::make_bynder(this, "ステージ/霧/最高高度", 3.0f);
	ImGui::bynder_ptr<float> fogMinLifetime = ImGui::make_bynder(this, "ステージ/霧/最短寿命", 9.0f);
	ImGui::bynder_ptr<float> fogMaxLifetime = ImGui::make_bynder(this, "ステージ/霧/最長寿命", 15.0f);
	ImGui::bynder_ptr<float> fogFadeInDuration = ImGui::make_bynder(this, "ステージ/霧/現れる時間", 1.5f);
	ImGui::bynder_ptr<float> fogFadeOutDuration = ImGui::make_bynder(this, "ステージ/霧/消える時間", 2.5f);
	ImGui::bynder_ptr<float> fogMinSize = ImGui::make_bynder(this, "ステージ/霧/最小サイズ", 4.5f);
	ImGui::bynder_ptr<float> fogMaxSize = ImGui::make_bynder(this, "ステージ/霧/最大サイズ", 9.0f);
	ImGui::bynder_ptr<float> fogDriftSpeed = ImGui::make_bynder(this, "ステージ/霧/流れる速さ", 0.12f);
	ImGui::bynder_ptr<Color> fogColor = ImGui::make_bynder(this, "ステージ/霧/色", Color(0.72f, 0.78f, 0.82f, 0.025f));
	bool fogPrewarmed = false;
	bool aracoreThreating = false;

	ChaseAudio chaseAudio;
	SoundSystem::VoiceId bgmId = SoundSystem::InvalidVoiceId;
};
