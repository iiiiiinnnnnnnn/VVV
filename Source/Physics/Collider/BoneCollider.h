#pragma once

#include "Physics/Core/CollidersDef.h"

class VMDLModel;

static Matrix MakeBoneOffsetWorld(const Matrix& boneWorld, const Matrix& offset)
{
    return offset * boneWorld;
}

class BoneCollider : public PhysicsComponent
{
public:
	void OnAwake() override;
    BoneCollider(Object* owner, LayerId layerId, VMDLModel* model, int nodeIndex, Matrix offset, PxMaterial* material,
        bool isTrigger, bool freezePositions, bool freezeRotations);
    ~BoneCollider() override;
    void OnEnabled() override;
    void OnDisabled() override;
    void LateUpdate() override;
    Vector3 GetWorldPosition() const;
    Actor* FindOverlapActorByTag(const std::string& tag) const;

protected:
    void InitializeShape();
    void UpdateShape();
    virtual PxShape* CreateShape(PxPhysics* physics, PxMaterial* material) const = 0;
    virtual PxTransform GetLocalPose() const { return PxTransform(PxIdentity); }
    // インスペクタ用にoffsetを位置と回転(度)で読み書き
    Vector3 GetOffsetPosition() const;
    Vector3 GetOffsetRotation() const;
    void SetOffset(const Vector3& position, const Vector3& rotation);

    PxShape* shape = nullptr;
    PxRigidDynamic* ghostActor = nullptr;
    PxMaterial* material = nullptr;
    VMDLModel* model = nullptr;
    int nodeIndex = -1;
    Matrix offset;
    bool isTrigger = true;
    bool freezePositions = false;
    bool freezeRotations = false;

    // インスペクタ
    ImGui::bynder_text nodeIndexText{this, "NodeIndex", [this] { return std::to_string(nodeIndex); }};
    ImGui::bynder_view<Vector3> offsetPositionView{this, "OffsetPos", [this] { return GetOffsetPosition(); },
        [this](const Vector3& value) { SetOffset(value, GetOffsetRotation()); }, true, ImGui::FlagType::standard, {.speed = 0.01f}};
    ImGui::bynder_view<Vector3> offsetRotationView{this, "OffsetRotation", [this] { return GetOffsetRotation(); },
        [this](const Vector3& value) { SetOffset(GetOffsetPosition(), value); }, true, ImGui::FlagType::standard, {.speed = 0.01f}};
    ImGui::bynder_view<bool> freezePositionsView{this, "Freeze Positions", freezePositions, true, ImGui::FlagType::onoff};
    ImGui::bynder_view<bool> freezeRotationsView{this, "Freeze Rotations", freezeRotations, true, ImGui::FlagType::onoff};
};
