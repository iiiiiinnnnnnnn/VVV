#include "VMDL.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#include "Animation/HumanoidFootIK.h"
#include "Animation/MultiLegFootIK.h"
#include "Application/SettingsAndDebug/PhysicsLayerManager.h"
#include "Core/Object/Object.h"
#include "Physics/Core/PhysicsComponent.h"
#include "VMDLModelComponent.h"
#include "Resource/ResourceManager.h"
#include "Resource/ResourcePath.h"

VMDL::VMDL(Object* owner, const std::string& path, bool buildEmbeddedColliders)
	: Component(owner), buildEmbeddedColliders(buildEmbeddedColliders), path(path)
{
}

VMDL::VMDL(Object* owner, std::shared_ptr<VMDLModel> model)
	: Component(owner), model(std::move(model))
{
	if (!this->model) Console::LogThrow("VMDLにはモデルが必要です");
}

void VMDL::OnAwake()
{
	PROFILE_FUNCTION();
	if (!model)
	{
		if (!SetPreloadResourceFiles({ResourceManager::Instance().ResolveResourcePath(path, ResourceManager::ResourceType::Model)}))
			Console::LogThrow("VMDLの先読みに失敗しました: " + path);
		model = ResourceManager::Instance().LoadModel(path, true);
		if (!model) Console::LogThrow("VMDLを読み込めません: " + path);
	}
	BuildModelComponents(buildEmbeddedColliders);
}

void VMDL::BuildModelComponents(bool buildEmbeddedColliders)
{
	PROFILE_FUNCTION();
	renderer = owner->AddComponent<VMDLModelComponent>(
		model, ModelShaderId::PBR, PBRRenderParams{}, buildEmbeddedColliders);
	renderer->Set_inspectorParent(this);
	renderer->Set_attachmentLayerId(GetAttachmentLayer());
	renderer->Awake();

	model->ApplyInitialMorphs();
}

void VMDL::OnDrawGUI()
{
	ImGui::TextWrapped("Path: %s", path.c_str());
	ImGui::Text("Model: %s", model ? "Loaded" : "Not loaded");
}

PhysicsComponent* VMDL::GetCollider(const std::string& name) const
{
	return renderer ? renderer->GetAttachmentCollider(name) : nullptr;
}

// VMDLに登録されたサウンドソースを名前で取得する
VMDLModel::VmdlSoundSource* VMDL::GetSoundSource(const std::string& name)
{
	if (!model) return nullptr;

	for (auto& source : model->Get_vmdlSoundData().sources)
	{
		if (source.name == name) return &source;
	}
	return nullptr;
}

// constなVMDLからサウンドソースを名前で取得する
const VMDLModel::VmdlSoundSource* VMDL::GetSoundSource(const std::string& name) const
{
	if (!model) return nullptr;

	for (const auto& source : model->Get_vmdlSoundData().sources)
	{
		if (source.name == name) return &source;
	}
	return nullptr;
}

void VMDL::Set_autoUpdateTransform(bool value)
{
	if (renderer) renderer->Set_autoUpdateTransform(value);
}

bool VMDL::ApplyMorph(const std::string& morphName)
{
	return model && model->ApplyMorph(morphName.c_str());
}

bool VMDL::EquipMeshCache(
	const std::string& slot, const std::string& path, const std::string& fallbackNodeName)
{
	// 装備ファイルも事前読込一覧へ追加
	std::vector<std::string> files = Get_preloadResourceFiles();
	const std::string modelPath = ResourceManager::Instance().ResolveResourcePath(path, ResourceManager::ResourceType::Model);
	if (std::find(files.begin(), files.end(), modelPath) == files.end())
	{
		files.push_back(modelPath);
		if (!SetPreloadResourceFiles(std::move(files))) return false;
	}
	return renderer && renderer->EquipMeshCache(slot, path, fallbackNodeName);
}

void VMDL::UnequipMeshCache(const std::string& slot)
{
	if (renderer) renderer->UnequipMeshCache(slot);
}

LayerId VMDL::GetAttachmentLayer() const
{
	if (owner->CompareTag("Player")) return Layers::Get("PlayerAtk");

	if (owner->CompareTag("Enemy")) return Layers::Get("EnemyAtk");

	if (owner->CompareTag("Prop")) return Layers::Get("Prop");

	return 0;
}

void VMDL::BuildFootIK(Animator* animator)
{
	if (!animator || humanFootIK || multiLegFootIK) return;

	const auto& settings = model->Get_vmdlIKSettings();
	if (settings.type == 0) return;

	const auto isValidLeg = [this](const VMDLModel::VmdlIKLeg& leg) {
		return model->GetNodeIndex(leg.root.c_str()) >= 0 &&
			   model->GetNodeIndex(leg.mid.c_str()) >= 0 &&
			   model->GetNodeIndex(leg.tip.c_str()) >= 0 &&
			   (leg.contact.empty() || model->GetNodeIndex(leg.contact.c_str()) >= 0);
	};
	if (settings.type == 1)
	{
		if (settings.legs.size() < 2 || !isValidLeg(settings.legs[0]) ||
			!isValidLeg(settings.legs[1]))
			return;
		const auto& left = settings.legs[0];
		const auto& right = settings.legs[1];
		humanFootIK = owner->AddComponent<HumanoidFootIK>(Layers::Get("Foot"), model.get(),
			animator, nullptr, settings.centerNode.c_str(), left.root.c_str(), left.mid.c_str(),
			left.tip.c_str(), left.contact.empty() ? nullptr : left.contact.c_str(),
			right.root.c_str(), right.mid.c_str(), right.tip.c_str(),
			right.contact.empty() ? nullptr : right.contact.c_str());
		humanFootIK->Set_inspectorParent(this);

		return;
	}

	multiLegFootIK =
		owner->AddComponent<MultiLegFootIK>(Layers::Get("Foot"), model.get(), animator);
	multiLegFootIK->Set_inspectorParent(this);
	multiLegFootIK->AddLegsFromVmdlSettings();
}
