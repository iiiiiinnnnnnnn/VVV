#include "Stage01.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#include "Resource/ResourceManager.h"
#include "Rendering/Core/Graphics.h"
#include "Gameplay/Camera/Camera.h"
#include "Gameplay/Actor/Deer.h"
#include "Rendering/Component/Terrain.h"
#include "Application/Time/GameTime.h"
#include "Gameplay/Actor/Aracore.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Actor/Crystal.h"
#include "Gameplay/Actor/RigidRock.h"

Stage01::Stage01(Player* player) : Stage(), player(player)
{
}

void Stage01::OnAwake()
{
	NormalizeParameters();

	ID3D11Device* device = Game::Graphics::Instance().GetDevice();
	Game::Graphics& graphics = Game::Graphics::Instance();
	graphics.GetSkyBoxRenderer()->Set_intensity(0.0f);

	bgmId = SoundSystem::Instance().Play("BGM/cave_ambient", SoundSystem::PlayOptions{.loop = true}, -1);

	if (!LoadVSTG("cave_02")) Console::LogThrow("ステージの読み込みに失敗しました");

	stageLoader = GetComponent<StageLoader>();
	if (player && stageLoader && stageLoader->HasPlayerStart())
	{
		// まぁ使わないとは思うけど、複数ある場合はランダムな初期位置から開始する
		player->SetSpawnTransform(stageLoader->GetRandomPlayerStartTransform());
	}

	//	パーティクル準備
	{
		//	パーティクル用画像ロード
		auto sozai = ResourceManager::Instance().LoadTexture("Resources/Image/particle256x256.png");

		//	パーティクルシステム生成
		particleSystem =
			std::make_unique<ParticleSystem>(device, sozai ? sozai->Get_shaderResourceView() : nullptr, 4, 4, 1000);
	}
	{
		// フォグ(霧)パーティクル用画像ロード
		auto fogTexture = ResourceManager::Instance().LoadTexture("Resources/Image/fog_particle.png");
		fogParticleSystem = std::make_unique<ParticleSystem>(
			device, fogTexture ? fogTexture->Get_shaderResourceView() : nullptr, 1, 1, 256);
	}

	//////////////////////////////////////////////////////
	// 登録したスポナー動作させるためのファクトリ関数
	// StageLoaderから読み込んでスポナーであるならここに来る
	//////////////////////////////////////////////////////

	// 動く石
	stageLoader->RegisterSpawnerFactory(
		"RigidRock", [](const Transform& transform, const std::string& modelPath, const std::string& spawnTag) {
			return std::make_shared<RigidRock>(transform, modelPath);
		});

	// 鹿
	stageLoader->RegisterSpawnerFactory(
		"Deer", [](const Transform& transform, const std::string& modelPath, const std::string& spawnTag) {
			auto deer = std::make_shared<Deer>(transform, modelPath, spawnTag == "BossField");
			deer->SetMonban(spawnTag == "門番");

			return std::move(deer);
		});

	// ボス
	Terrain* terrain = GetComponent<Terrain>();
	stageLoader->RegisterSpawnerFactory(
		"Aracore", [player = player, terrain, loader = stageLoader](
					   const Transform& transform, const std::string& modelPath, const std::string& spawnTag) {
			auto queen = std::make_shared<Aracore>(player, transform, terrain, modelPath);
			queen->Set_stageLoader(loader);

			return queen;
		});

	// 結晶
	stageLoader->RegisterSpawnerFactory(
		"Crystal", [](const Transform& transform, const std::string& modelPath, const std::string& spawnTag) {
			return std::make_shared<Crystal>(transform, modelPath, spawnTag == "立ち入り禁止");
		});
}

Stage01::~Stage01()
{
	chaseAudio.Stop();
	SoundSystem::Instance().Stop(bgmId);
}

void Stage01::Update()
{
	Stage::Update();
	UpdateAmbientBgm();
}

void Stage01::UpdateAmbientBgm()
{
	PROFILE_FUNCTION();
	// player死んだらbgm全部止める
	if (player && player->IsDead())
	{
		chaseAudio.Stop();
		SoundSystem::Instance().Stop(bgmId);
		bgmId = SoundSystem::InvalidVoiceId;

		return;
	}

	bool chasingPlayer = false;
	aracoreThreating = false;

	float largeLife = 0.0f;

	for (const auto* aracore : Actor::FindAll<Aracore>())
	{
		// aracoreで管理すると複数音が鳴るので多少余計な計算が入ってもステージ側でまとめて管理する
		if (!aracore->Is_active() || aracore->IsDead() || !aracore->Is_chasingPlayer()) continue;

		largeLife = std::max(aracore->Get_life(), largeLife);
		chasingPlayer = true;
		if (aracore->IsThreating())
		{
			aracoreThreating = true;
		}
		break;
	}

	chaseAudio.Update(chasingPlayer, largeLife, aracoreThreating);

	if (chaseAudio.IsPlaying())
	{
		SoundSystem::Instance().Stop(bgmId);
		bgmId = SoundSystem::InvalidVoiceId;

		return;
	}
	if (!SoundSystem::Instance().IsPlaying(bgmId))
	{
		bgmId = SoundSystem::Instance().Play("BGM/cave_ambient", SoundSystem::PlayOptions{.loop = true}, -1);
	}
}

void Stage01::OnUpdate()
{
	PROFILE_FUNCTION();
	////////////////////////////////////////////////////////////////////////
	// particle systemを直接計算(ParticleSystemは手動で使うEffectみたいな感じ)
	// しかしジオメトリシェーダーで位置やカメラ情報から4頂点を生成してる
	////////////////////////////////////////////////////////////////////////

	//	降雪
	Vector3 pos = Vector3((rand() % 30 - 15) * 0.1f, rand() % 30 * 0.1f + 1, (rand() % 30 - 15) * 0.1f + 3);

	int max = 2;

	for (int i = 0; i < max; i++)
	{
		//	発生位置
		Vector3 p = {0, 0, 0};
		p.x = pos.x + (rand() % 10001 - 5000) * 0.01f;
		p.y = pos.y;
		p.z = pos.z + (rand() % 10001 - 5000) * 0.01f;
		//	発生方向
		Vector3 v = {0, 0, 0};
		v.y = -(rand() % 10001) * 0.0002f - 0.002f;
		//	力
		Vector3 f = {0, 0, 0};
		f.x = (rand() % 10001) * 0.00001f + 0.1f;
		f.z = (rand() % 10001 - 5000) * 0.00001f;
		//	大きさ
		Vector2 s = {0.2f, 0.2f};

		particleSystem->Set(12, 5, p, v, f, s);
	}

	particleSystem->Update();

	// 煙

	if (!fogParticleSystem) return;

	if (!fogPrewarmed)
	{
		for (int i = 0; i < 96; ++i) SpawnFogParticle();
		fogPrewarmed = true;
	}

	const auto spawnCount = fogSpawnTimer.TickCount(fogSpawnRate.get() * Game::Time::deltaTime);

	for (std::size_t i = 0; i < spawnCount; ++i) SpawnFogParticle();
	fogParticleSystem->Update();
}

void Stage01::RenderEffects(const RenderContext& rc)
{
	// 降雪
	rc.graphics->AdditiveBlendState->Bind(rc.deviceContext);
	rc.graphics->DepthReadState->Bind(rc.deviceContext);
	rc.graphics->SolidRasterizerState->Bind(rc.deviceContext);
	particleSystem->Render(rc);

	// 霧
	if (!fogParticleSystem) return;

	rc.graphics->TransparentBlendState->Bind(rc.deviceContext);
	fogParticleSystem->Render(rc);
}

void Stage01::OnDrawGUI()
{
	ImBynder::Manager::DrawOwner(this);
	chaseAudio.DrawGUI();
	NormalizeParameters();
}

void Stage01::NormalizeParameters()
{
	fogSpawnRate = std::clamp(fogSpawnRate.get(), 0.0f, 30.0f);
	fogAreaHalfWidth = std::clamp(fogAreaHalfWidth.get(), 1.0f, 500.0f);
	fogAreaHalfDepth = std::clamp(fogAreaHalfDepth.get(), 1.0f, 500.0f);
	fogMinHeight = std::clamp(fogMinHeight.get(), -10.0f, 20.0f);
	fogMaxHeight = std::clamp(fogMaxHeight.get(), fogMinHeight.get(), 20.0f);
	fogMinLifetime = std::clamp(fogMinLifetime.get(), 0.1f, 30.0f);
	fogMaxLifetime = std::clamp(fogMaxLifetime.get(), fogMinLifetime.get(), 30.0f);
	fogFadeInDuration = std::clamp(fogFadeInDuration.get(), 0.0f, fogMinLifetime.get());
	fogFadeOutDuration = std::clamp(fogFadeOutDuration.get(), 0.0f, fogMinLifetime.get());
	fogMinSize = std::clamp(fogMinSize.get(), 0.1f, 30.0f);
	fogMaxSize = std::clamp(fogMaxSize.get(), fogMinSize.get(), 30.0f);
	fogDriftSpeed = std::clamp(fogDriftSpeed.get(), 0.0f, 5.0f);
}

void Stage01::SpawnFogParticle()
{
	if (!fogParticleSystem) return;

	const Vector3 position =
		transform.position + Vector3(Random::Range(-fogAreaHalfWidth.get(), fogAreaHalfWidth.get()),
								 Random::Range(fogMinHeight.get(), fogMaxHeight.get()),
								 Random::Range(-fogAreaHalfDepth.get(), fogAreaHalfDepth.get()));
	const float driftAngle = Random::Range(0.0f, DirectX::XM_2PI);
	const Vector3 velocity = {cosf(driftAngle) * fogDriftSpeed.get(), Random::Range(0.0f, fogDriftSpeed.get() * 0.25f),
		sinf(driftAngle) * fogDriftSpeed.get()};
	const float size = Random::Range(fogMinSize.get(), fogMaxSize.get());
	const Vector2 particleSize = {size * Random::Range(0.8f, 1.2f), size * Random::Range(0.55f, 0.9f)};

	fogParticleSystem->Set(0, Random::Range(fogMinLifetime.get(), fogMaxLifetime.get()), position, velocity,
		Vector3::Zero, particleSize, false, 0.0f, fogColor.get(), fogFadeInDuration.get(), fogFadeOutDuration.get());
}

// 追跡BGMの再生とフェード

bool Stage01::ChaseAudio::IsPlaying() const
{
	return SoundSystem::Instance().IsPlaying(voiceId);
}

void Stage01::ChaseAudio::Update(bool engaged, float life, bool threatening)
{
	SoundSystem& sound = SoundSystem::Instance();

	const bool lastTime = engaged && life <= 100.0f;
	retryRemaining = std::max(retryRemaining - Game::Time::unscaledDeltaTime, 0.0f);

	if (engaged && retryRemaining <= 0.0f && !sound.IsPlaying(voiceId))
	{
		SoundSystem::PlayOptions options;
		options.volume = 0.0f;
		options.loop = true;
		voiceId = sound.Play("BGM/boss_battle", options, -1);
		if (!voiceId) retryRemaining = 1.0f;
		volume = 0.0f;
	}

	if (!sound.IsPlaying(voiceId))
	{
		voiceId = SoundSystem::InvalidVoiceId;
		volume = 0.0f;

		return;
	}

	const float deltaTime = std::max(Game::Time::unscaledDeltaTime, 0.0f);
	if (engaged) volume = std::min(volume + deltaTime / std::max(fadeInSeconds.get(), 0.001f), 1.0f);
	else volume = std::max(volume - deltaTime / std::max(fadeOutSeconds.get(), 0.001f), 0.0f);

	if (volume <= 0.0f && !engaged)
	{
		Stop();

		return;
	}

	const float threatVolumeScale = threatening ? 0.5f : 1.0f;
	if (!sound.SetVolume(voiceId, volume * threatVolumeScale))
	{
		Stop();
		retryRemaining = 1.0f;
	}
}

void Stage01::ChaseAudio::Stop()
{
	if (voiceId != SoundSystem::InvalidVoiceId) SoundSystem::Instance().Stop(voiceId);
	voiceId = SoundSystem::InvalidVoiceId;
	volume = 0.0f;
}

void Stage01::ChaseAudio::DrawGUI()
{
	ImBynder::Manager::DrawOwner(this);
	fadeInSeconds = std::clamp(fadeInSeconds.get(), 0.0f, 10.0f);
	fadeOutSeconds = std::clamp(fadeOutSeconds.get(), 0.0f, 10.0f);
}
