#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "Rendering/Effect/Effect.h"
#include "Resource/VMDLModel.h"

class VMDLParticleEmitterComponent : public Component
{
public:
	void OnAwake() override;
	VMDLParticleEmitterComponent(Object* owner, VMDLModel* model,
		const VMDLModel::VmdlParticleEmitter& settings, bool initiallyEmitting);
	~VMDLParticleEmitterComponent() override;
	void OnLateUpdate() override;
	void RenderParticles(const RenderContext& rc);
	const char* GetDebugName() const override { return ICON_FA_MAGIC " エフェクト"; }
	void SetEmitting(bool value);
	IS(emitting)
	bool IsPlaying() const { return !playbacks.empty(); }
	void Play(bool detached = false);
	void Set_settings(const VMDLModel::VmdlParticleEmitter& value);
	GETTER_NAMED(settings.name, emitterName)
	bool Is_valid() const { return effect && effect->Is_valid(); }

private:
	struct Playback
	{
		Effekseer::Handle handle = -1;
		Matrix initialTransform = Matrix::Identity;
	};

	Matrix Get_worldTransform() const;
	void Stop();
	int GetUpdateOrder() const override { return 10; }
	VMDLModel* model = nullptr;
	VMDLModel::VmdlParticleEmitter settings;
	Vector3 worldPositionOffset = Vector3::Zero;
	std::shared_ptr<Effect> effect;
	std::vector<Playback> playbacks;
	bool emitting = false;

	// インスペクタ
	ImGui::bynder_view<bool> emittingView{this, "再生中", [this] { return emitting; },
		[this](bool value) { SetEmitting(value); }, true, ImGui::FlagType::onoff};
	ImGui::bynder_button playButton{this, "再生", [this] { Play(); }};
	ImGui::bynder_text nameText{this, "Name", [this] { return settings.name; }};
	ImGui::bynder_text effectText{this, "Effect", [this] { return settings.effectName; }};

public:
	SETTER(worldPositionOffset)
};
