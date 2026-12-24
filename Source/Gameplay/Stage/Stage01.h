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
		ImGui::bynder_float fadeInSeconds{this, "ステージ/追跡BGM/大きくなる時間", 1.0f, true, ImGui::FlagType::_2_seconds};
		ImGui::bynder_float fadeOutSeconds{this, "ステージ/追跡BGM/小さくなる時間", 1.5f, true, ImGui::FlagType::_2_seconds};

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
	ImGui::bynder_float fogSpawnRate{this, "ステージ/霧/発生頻度", 12.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogAreaHalfWidth{this, "ステージ/霧/発生範囲の横半径", 35.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogAreaHalfDepth{this, "ステージ/霧/発生範囲の奥行き半径", 35.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogMinHeight{this, "ステージ/霧/最低高度", 0.15f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogMaxHeight{this, "ステージ/霧/最高高度", 3.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogMinLifetime{this, "ステージ/霧/最短寿命", 9.0f, true, ImGui::FlagType::_1_seconds};
	ImGui::bynder_float fogMaxLifetime{this, "ステージ/霧/最長寿命", 15.0f, true, ImGui::FlagType::_1_seconds};
	ImGui::bynder_float fogFadeInDuration{this, "ステージ/霧/現れる時間", 1.5f, true, ImGui::FlagType::_2_seconds};
	ImGui::bynder_float fogFadeOutDuration{this, "ステージ/霧/消える時間", 2.5f, true, ImGui::FlagType::_2_seconds};
	ImGui::bynder_float fogMinSize{this, "ステージ/霧/最小サイズ", 4.5f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogMaxSize{this, "ステージ/霧/最大サイズ", 9.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float fogDriftSpeed{this, "ステージ/霧/流れる速さ", 0.12f, true, ImGui::FlagType::standard};
	ImGui::bynder_color fogColor{this, "ステージ/霧/色", Color(0.72f, 0.78f, 0.82f, 0.025f), true, ImGui::FlagType::standard};
	bool fogPrewarmed = false;
	bool aracoreThreating = false;

	ChaseAudio chaseAudio;
	SoundSystem::VoiceId bgmId = SoundSystem::InvalidVoiceId;
};
