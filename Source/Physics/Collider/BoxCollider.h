#include "Physics/Core/CollidersDef.h"

#pragma once

#include "Core/Foundation/Property.h"

#include "PhysicsMaterialViews.h"

class BoxCollider : public PhysicsComponent {
public:
    BoxCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, const Vector3& size, PxMaterial* material = nullptr);
    BoxCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, const Vector3& size, const Vector3& localPosition, PxMaterial* material = nullptr);
    ~BoxCollider() override { if (shape) shape->release(); }
    void OnAwake() override;
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_SHAPES " 箱コライダー"; }

    GETTER(size)
    GETTER(localPosition)
	void Set_size(const Vector3& value);
private:
    PxTransform MakeLocalPose() const;
    void UpdateShape();
    PxShape* shape = nullptr;
    Rigidbody* rigidbody = nullptr;
    PxMaterial* material = nullptr;
    Vector3 size = Vector3::One;
    Vector3 localPosition = Vector3::Zero;

    // インスペクタ
    PhysicsMaterialViews materialViews{this, material};
    ImGui::bynder_view<Vector3> sizeView{this, "Size", size, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 100.0f}, [this] { UpdateShape(); }};
    ImGui::bynder_view<Vector3> localPositionView{this, "Local Position", localPosition, true, ImGui::FlagType::standard, {.speed = 0.01f}, [this] { UpdateShape(); }};
};
