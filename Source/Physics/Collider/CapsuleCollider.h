#include "Physics/Core/CollidersDef.h"

#include "PhysicsMaterialViews.h"

class CapsuleCollider : public PhysicsComponent {
public:
    CapsuleCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, float radius, float height, PxMaterial* material = nullptr);
    CapsuleCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, float radius, float height, const Vector3& localPosition, PxMaterial* material = nullptr);
    void OnAwake() override;
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_SHAPES " カプセルコライダー"; }

    GETTER(radius)
    GETTER(height)
    GETTER(localPosition)
private:
    PxTransform MakeLocalPose() const;
    void UpdateShape();
    PxShape* shape = nullptr;
    Rigidbody* rigidbody = nullptr;
    PxMaterial* material = nullptr;
    float radius;
    float height;
    Vector3 localPosition;

    // インスペクタ
    PhysicsMaterialViews materialViews{this, material};
    ImGui::bynder_view<float> radiusView{this, "Radius", radius, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 100.0f}, [this] { UpdateShape(); }};
    ImGui::bynder_view<float> heightView{this, "Height", height, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.01f, .max = 100.0f}, [this] { UpdateShape(); }};
    ImGui::bynder_view<Vector3> localPositionView{this, "Local Position", localPosition, true, ImGui::FlagType::standard, {.speed = 0.01f}, [this] { UpdateShape(); }};
};