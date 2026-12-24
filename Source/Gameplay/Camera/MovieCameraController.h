#pragma once

#include "Core/Foundation/Property.h"

#include "CameraController.h"
#include "Core/Object/Transform.h"
#include "Audio/SoundSystem.h"
#include "Core/Foundation/Easing.h"
#include "Resource/VMDLModel.h"
#include "Rendering/Shader/GamePostProcess.h"

class Stage;
class Effect;
class Actor;
class FreeCameraController;
class VMDLModelComponent;

class MovieCameraController : public CameraController
{
public:
	enum class QteResult
	{
		None,
		Success,
		Failed
	};
	struct CameraKey
	{
		float time = 0.0f;
		Vector3 eye = {8, 5, -12};
		Vector3 focus = {0, 2, -3};
		float fov = 55.0f;
		int easing = static_cast<int>(Easing::Type::InOutSine);
		bool cut = false;
	};
	struct ActorKey
	{
		float time = 0.0f;
		Vector3 position = Vector3::Zero;
		float yaw = 0.0f;
		int easing = static_cast<int>(Easing::Type::InOutSine);
	};
	struct MotionKey
	{
		float time = 0.0f;
		std::string animation;
		float offset = 0.0f;
		float speed = 1.0f;
		bool loop = false;
	};
	struct EffectKey
	{
		float time = 0.0f;
		json settings;
		int easing = static_cast<int>(Easing::Type::InOutSine);
	};
	struct ParticleKey
	{
		float time = 0.0f;
		std::string path;
		float duration = 1.0f;
		Vector3 position = {0, 1, 0};
		Vector3 rotation = Vector3::Zero;
		Vector3 scale = Vector3::One;
		float speed = 1.0f;
		int target = 0; // 0: ムービー基準位置、1: プレイヤー、2: ボス
		bool follow = true;
		bool billboard = false;
		int seed = 0;
	};
	struct TimeScaleKey
	{
		float time = 0.0f;
		float scale = 1.0f;
		int easing = static_cast<int>(Easing::Type::InOutSine);
		bool interpolate = false;
	};
	struct SoundKey
	{
		float time = 0.0f;
		std::string path;
		float duration = 2.0f;
		float volume = 1.0f;
		float pitch = 1.0f;
		float pan = 0.0f;
		bool loop = false;
	};
	struct VibrationKey
	{
		float time = 0.0f;
		float duration = 0.3f;
		float power = 1.0f;
	};
	struct Sequence
	{
		float duration = 5.0f;
		float qteStart = 2.5f;
		float qteEnd = 3.5f;
		bool qteEnabled = true;
		std::vector<CameraKey> cameras;
		std::vector<ActorKey> player;
		std::vector<ActorKey> boss;
		std::vector<MotionKey> playerMotions;
		std::vector<MotionKey> bossMotions;
		std::vector<EffectKey> effects;
		std::vector<ParticleKey> particles;
		std::vector<TimeScaleKey> timeScales;
		std::vector<SoundKey> sounds;
		std::vector<VibrationKey> vibrations;
	};

	MovieCameraController(Object* owner);
	~MovieCameraController() override;
	const char* GetDebugName() const override { return ICON_FA_VIDEO "演出カメラ制御"; }

	void SyncCameraToController(const Camera& camera) override;
	void SyncControllerToCamera(Camera& camera) override;
	bool Begin(Stage& stage, Actor& player, Actor* boss, Game::PostProcess& postProcess);
	bool BeginPlayback(Stage& stage, Actor& player, Actor& boss, Game::PostProcess& postProcess);
	void End(bool keepActorPositions = false);
	void Tick(bool qtePressed = false);

	QteResult ConsumeQteResult();
	float GetQteRemaining() const;
	float GetQteDuration() const;
	void DrawEditor();
	void ApplyPostEffects(Game::PostProcess& postProcess) const;

	IS(editing)
	IS(runtimePlayback)
	GETTER(playbackResult)
	GETTER(lastError)

private:
	struct ActorState
	{
		Actor* actor = nullptr;
		VMDLModelComponent* renderer = nullptr;
		Transform transform;
		bool active = true;
		std::vector<VMDLModel::NodePose> pose;
	};
	struct VisibilityState
	{
		Actor* actor;
		bool active;
	};
	struct CameraState
	{
		Camera* camera;
		int priority;
	};
	struct ControllerState
	{
		CameraController* controller;
		bool active;
	};
	struct ParticlePlayback
	{
		std::shared_ptr<Effect> effect;
		int handle = -1;
		float frame = -1.0f;
		Matrix transform = Matrix::Identity;
		bool started = false;
	};
	struct SoundPlayback
	{
		SoundSystem::VoiceId voice = SoundSystem::InvalidVoiceId;
		bool started = false;
		bool paused = false;
	};

	// 再生
	void Seek(float time);
	void Scrub(float time);
	void AdvanceTime(float deltaTime);
	void TickPlayback(bool qtePressed);
	void Evaluate();
	void EvaluateActor(ActorState& actor, const std::vector<ActorKey>& keys, const std::vector<MotionKey>& motions);
	float GetMovieTimeScale(float time) const;
	void ResolveQte(QteResult result);
	void PlaceAtStageCenter();

	// 音、振動、エフェクト
	void UpdateSounds(float previousTime);
	void StopSounds();
	void UpdateVibrations(float previousTime);
	void EvaluateParticles();
	void StopParticles();
	Matrix GetParticleTransform(const ParticleKey& key) const;

	// キー編集
	void SeedSequence();
	void RegisterKey();
	void DeleteKey();
	void SelectKey(int track, int index);
	void PushUndo();
	void Undo();
	void Redo();
	bool Save(const std::filesystem::path& path);
	bool Load(const std::filesystem::path& path);

	// エディタ画面
	void HandleEditorShortcuts();
	void DrawToolbar();
	void DrawPlaybackControls();
	void DrawTimeline();
	void DrawSequenceSettings();
	void DrawKeyList();
	void DrawInspector();
	bool DrawKeyFields(CameraKey& key);
	bool DrawKeyFields(ActorKey& key);
	bool DrawKeyFields(MotionKey& key);
	bool DrawKeyFields(EffectKey& key);
	bool DrawKeyFields(ParticleKey& key);
	bool DrawKeyFields(TimeScaleKey& key);
	bool DrawKeyFields(SoundKey& key);
	bool DrawKeyFields(VibrationKey& key);

	// 参照先
	Stage* stage = nullptr;
	Camera* camera = nullptr;
	FreeCameraController* freeCamera = nullptr;
	Game::PostProcess* moviePostProcess = nullptr;
	std::shared_ptr<Actor> temporaryBoss;

	// タイムライン
	Sequence sequence;
	std::filesystem::path documentPath;
	std::string lastError;

	// 再生の状態
	float cursor = 0.0f;
	bool playing = false;
	bool loop = true;
	bool runtimePlayback = false;
	int playbackResult = 0;
	int qteResult = 0;
	QteResult pendingQteResult = QteResult::None;

	// 再生中の見た目
	Vector3 origin = Vector3::Zero;
	float fov = 55.0f;
	json currentPostSettings;
	ActorState playerState;
	ActorState bossState;

	// 音とエフェクト
	std::vector<SoundPlayback> soundPlaybacks;
	SoundSystem::VoiceId previewSound = SoundSystem::InvalidVoiceId;
	std::vector<ParticlePlayback> particlePlaybacks;
	float particleCursor = -1.0f;

	// エディタ
	bool editing = false;
	bool freeView = false;
	bool closeRequested = false;
	bool dirty = false;
	int selectedTrack = 0;
	int selectedKey = -1;

	// Undo
	std::vector<Sequence> undoStack, redoStack;
	bool dragUndoSaved = false;
	bool editUndoSaved = false;

	// 新規キーの下書き
	SoundKey soundDraft;
	ParticleKey particleDraft;
	VibrationKey vibrationDraft;

	// 選択リスト
	std::vector<std::string> soundPaths;
	std::string soundSearch;
	bool soundPathsLoaded = false;
	std::vector<std::string> particlePaths;
	std::string particleSearch;
	bool particlePathsLoaded = false;

	// 終了時に戻す値
	Vector3 savedEye, savedFocus, savedUp;
	float savedFov = 55.0f;
	float savedTimeScale = 1.0f;
	bool wasPaused = false;
	json savedPostSettings;
	std::vector<VisibilityState> visibility;
	std::vector<CameraState> cameraStates;
	std::vector<ControllerState> controllerStates;
};
