#pragma once

#include "Physics/Core/CollidersDef.h"
#include "BoneCollider.h"

class VMDLModel;

class BoneBoxCollider : public BoneCollider
{
public:
    BoneBoxCollider(Object* owner, LayerId layerId, VMDLModel* model, int nodeIndex, const Vector3& size,
        Matrix offset = Matrix::Identity, PxMaterial* material = nullptr,
        bool isTrigger = true, bool freezePositions = false, bool freezeRotations = false);
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_SHAPES " ボーン箱コライダー"; }

private:
    PxShape* CreateShape(PxPhysics* physics, PxMaterial* material) const override;
private:
    Vector3 size = Vector3::One;

    // インスペクタ
    ImGui::bynder_view<Vector3> sizeView{this, "Size", size, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 10.0f}, [this] { InitializeShape(); }};
};
