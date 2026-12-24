#pragma once

#include "Physics/Core/CollidersDef.h"
#include "BoneCollider.h"

class VMDLModel;

class BoneSphereCollider : public BoneCollider
{
public:
    BoneSphereCollider(Object* owner, LayerId layerId, VMDLModel* model, int nodeIndex, float radius,
        Matrix offset = Matrix::Identity, PxMaterial* material = nullptr,
        bool isTrigger = true, bool freezePositions = false, bool freezeRotations = false);
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_SHAPES " ボーン球コライダー"; }

private:
    PxShape* CreateShape(PxPhysics* physics, PxMaterial* material) const override;
private:
    float radius = 0.5f;

    // インスペクタ
    ImGui::bynder_view<float> radiusView{this, "Radius", radius, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 10.0f}, [this] { InitializeShape(); }};
};
