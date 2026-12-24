#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "Resource/VMDLModel.h"
#include "Core/Object/Transform.h"

class Rigidbody;
class Actor;

class BoneFollower : public Component
{
public:
	BoneFollower(
		Object* owner, VMDLModel* targetModel, const std::string& targetNodeName, const Transform& offset = {});

	BoneFollower(Object* owner, VMDLModel* targetModel, int targetNodeIndex, const Transform& offset = {});

	void OnAwake() override;
	void OnUpdate() override;
	const char* GetDebugName() const override
	{
		return ICON_FA_BONE " ボーン追従";
	}

	void Set_target(VMDLModel* targetModel, const std::string& targetNodeName);
	void Set_target(VMDLModel* targetModel, int targetNodeIndex);

	void Set_offset(const Vector3& position, const Quaternion& rotation = Quaternion::Identity,
		const Vector3& scale = Vector3::One);

private:
	void ApplyFollow();
	void SyncRigidbody(Actor* ownerActor);

	VMDLModel* targetModel = nullptr;
	int targetNodeIndex = -1;
	std::string targetNodeName;
	Transform offset;

public:
	SETTER(offset)

private:
	// インスペクタ
	ImGui::bynder_text targetText{this, "Target Node", [this] { return std::format("[{}]{}", targetNodeIndex, targetNodeName); }};
	ImGui::bynder_custom offsetView{this, "Offset", [this] { offset.DrawGUI(); }};
};
