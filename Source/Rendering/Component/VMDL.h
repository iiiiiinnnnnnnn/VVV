#pragma once

#include "Core/Foundation/Property.h"


#include "Application/SettingsAndDebug/PhysicsLayerManager.h"
#include "Core/Object/Component.h"
#include "Resource/VMDLModel.h"
#include "VMDLModelComponent.h"

class Animator;
class HumanoidFootIK;
class MultiLegFootIK;
class PhysicsComponent;

class VMDL : public Component
{
public:
	void OnAwake() override;
	VMDL(Object* owner, const std::string& path, bool buildEmbeddedColliders = true);
	VMDL(Object* owner, std::shared_ptr<VMDLModel> model);

	const char* GetDebugName() const override { return ICON_FA_CUBES " VMDLモデル"; }

	GETTER(path)
	GETTER_NAMED(model, sharedModel)
	GETTER_PTR(model)
	GETTER(renderer)
	// 呼び出し側で追加したAnimatorを使い、VMDLの設定からFootIKを構築する。
	void BuildFootIK(Animator* animator);
	GETTER(humanFootIK)
	GETTER(multiLegFootIK)
	PhysicsComponent* GetCollider(const std::string& name) const;
	VMDLModel::VmdlSoundSource* GetSoundSource(const std::string& name);
	const VMDLModel::VmdlSoundSource* GetSoundSource(const std::string& name) const;
	void Set_autoUpdateTransform(bool value);
	void SetModelYawOffset(float radians)
	{
		if (renderer) renderer->SetModelYawOffset(radians);
	}
	void UpdateTransform(const Matrix& actorTransform)
	{
		if (renderer) renderer->UpdateModelTransform(actorTransform);
	}
	bool ApplyMorph(const std::string& morphName);
	bool EquipMeshCache(
		const std::string& slot, const std::string& path, const std::string& fallbackNodeName = {});
	void UnequipMeshCache(const std::string& slot);

	template <typename T> T* GetCollider(const std::string& name) const
	{
		return dynamic_cast<T*>(GetCollider(name));
	}

private:
	void BuildModelComponents(bool buildEmbeddedColliders = true);
	LayerId GetAttachmentLayer() const;

	bool buildEmbeddedColliders = true;
	std::string path;
	std::shared_ptr<VMDLModel> model;
	VMDLModelComponent* renderer = nullptr;
	HumanoidFootIK* humanFootIK = nullptr;
	MultiLegFootIK* multiLegFootIK = nullptr;

	// インスペクタ
	ImGui::bynder_text pathText{this, "Path", [this] { return path; }};
	ImGui::bynder_text modelText{this, "Model", [this] { return model ? "Loaded" : "Not loaded"; }};
};
