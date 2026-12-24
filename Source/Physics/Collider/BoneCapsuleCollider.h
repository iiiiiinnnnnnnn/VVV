#pragma once

#include "Physics/Core/CollidersDef.h"
#include "BoneCollider.h"

class VMDLModel;

class BoneCapsuleCollider : public BoneCollider
{
public:
    BoneCapsuleCollider(Object* owner, LayerId layerId, VMDLModel* model, int nodeIndex, float radius,
        float height, Matrix offset = Matrix::Identity, PxMaterial* material = nullptr,
        bool isTrigger = true, bool freezePositions = false, bool freezeRotations = false);
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_SHAPES " ボーンカプセルコライダー"; }

private:
    PxShape* CreateShape(PxPhysics* physics, PxMaterial* material) const override;
    PxTransform GetLocalPose() const override;
private:
    float radius = 0.5f;
    float height = 1.0f;

    // インスペクタ
    ImGui::bynder_view<float> radiusView{this, "Radius", radius, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 10.0f}, [this] { InitializeShape(); }};
    ImGui::bynder_view<float> heightView{this, "Height", height, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 10.0f}, [this] { InitializeShape(); }};
};
