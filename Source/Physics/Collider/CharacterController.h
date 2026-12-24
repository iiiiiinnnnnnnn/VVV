// CharacterController.h
#pragma once

#include "Core/Foundation/Property.h"

#include <bitset>

#include "Physics/Core/PhysicsComponent.h"
#include "Physics/Core/PhysicsManager.h"
#include "Core/Object/Object.h"

class Actor;

class CharacterController : public PhysicsComponent {
public:
	void OnAwake() override;
    CharacterController(Object* owner, LayerId layerId, float radius, float height);
    ~CharacterController();
    void Update() override;
    void LateUpdate() override;
    void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_STREET_VIEW " キャラクターコントローラー"; }
    void Move(const Vector3& velocity);
    bool IsPathBlocked(const Vector3& destination, const Actor* targetActor = nullptr) const;
    void SetPosition(const Vector3& pos);
	void SetPosition(float x, float y, float z) { SetPosition(Vector3(x, y, z)); }
    void SetFootPosition(const Vector3& pos);
    void SetOwnerAnchorOffsetY(float value);
    void SetOwnerAnchorAtCenter(bool value);
    void SetDebugRenderPosition(const Vector3& position);
    void ClearDebugRenderPosition();
    IS(pushable)
	void SetLayerIgnored(LayerId layer, bool ignored)
	{
		if (layer >= EditableLayerCount) return;
		ignoredLayers.set(layer, ignored);
	}
	bool IgnoresLayer(LayerId layer) const override
	{
		return layer < EditableLayerCount && ignoredLayers.test(layer);
	}
	void SetActorTagIgnored(const std::string& tag, bool ignored);
	bool IgnoresCollider(const PhysicsComponent& other) const override;
    void SetStepOffset(float value);
    void SetConstrainedClimbing(bool value)
    {
        constrainedClimbing = value;
        if (!controller) return;

        PxCapsuleController* capsule = static_cast<PxCapsuleController*>(controller);
        capsule->setClimbingMode(
            value
            ? PxCapsuleClimbingMode::eCONSTRAINED
            : PxCapsuleClimbingMode::eEASY);
    }
    void SetSlopeLimitDeg(float value);
    void Set_contactOffset(float value);
    void ReleaseController();
    float GetSlopeLimitDeg() const
    {
        if (!controller) return slopeLimitDeg;
        return DirectX::XMConvertToDegrees(acosf(std::clamp(controller->getSlopeLimit(), 0.0f, 1.0f)));
    }
    float Get_radius() const { return controller ? static_cast<PxCapsuleController*>(controller)->getRadius() : radius; }
    float GetHeight() const
    {
        if (!controller) return height + radius * 2.0f;
        auto* capsule = static_cast<PxCapsuleController*>(controller);
        return capsule->getHeight() + capsule->getRadius() * 2.0f;
    }
    IS(grounded)
    bool HitSideOnLastMove() const { return hitSideOnLastMove; }

private:
    void ApplyGravity();
    void SyncOwnerTransform();
    float GetFootToControllerCenter() const;

    float stepOffset = 0.1f;
    float slopeLimitDeg = 45.0f;
    float contactOffset = 0.1f;
    bool constrainedClimbing = false;
    float radius;
    float height;
    PxController* controller = nullptr;
    CCHitReport* hitReport = nullptr;
    bool grounded = false;
    bool hitSideOnLastMove = false;
    bool useGravity = true;
    bool pushable = true;
	std::bitset<EditableLayerCount> ignoredLayers;
	std::string ignoredActorTag;
    float verticalVelocity = 0.0f;
    float gravity = -9.81f;
    float ownerAnchorOffsetY = 0.0f;
    bool ownerAnchorAtCenter = false;
    Vector3 debugRenderPosition = Vector3::Zero;
    bool useDebugRenderPosition = false;

    // インスペクタ(controllerが持つ値は関数で読み書き)
    PxCapsuleController* GetCapsule() const { return static_cast<PxCapsuleController*>(controller); }
    void SetShape(float newRadius, float newHeight);
    void SetContactOffsetKeepingPosition(float value);

    ImGui::bynder_text groundedText{this, "Grounded", [this] { return grounded; }};
    ImGui::bynder_text positionText{this, "Position", [this] {
        if (!controller) return std::string("PhysX controller is not available.");
        const PxExtendedVec3 position = controller->getPosition();
        return std::format("({:.2f}, {:.2f}, {:.2f})", position.x, position.y, position.z);
    }};
    ImGui::bynder_view<bool> useGravityView{this, "Use Gravity", useGravity, true, ImGui::FlagType::onoff};
    ImGui::bynder_view<float> gravityView{this, "Gravity", gravity, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = -100.0f, .max = 100.0f}};
    ImGui::bynder_view<float> radiusView{this, "Shape/Radius", [this] { return Get_radius(); },
        [this](float value) { if (controller) SetShape(value, GetCapsule()->getHeight()); }, true, ImGui::FlagType::standard,
        {.speed = 0.01f, .min = 0.01f, .max = 10.0f}};
    ImGui::bynder_view<float> heightView{this, "Shape/Height",
        [this] { return controller ? GetCapsule()->getHeight() : height; },
        [this](float value) { if (controller) SetShape(GetCapsule()->getRadius(), value); }, true, ImGui::FlagType::standard,
        {.speed = 0.01f, .min = 0.01f, .max = 10.0f}};
    ImGui::bynder_view<float> stepOffsetView{this, "Settings/Step Offset",
        [this] { return controller ? controller->getStepOffset() : stepOffset; },
        [this](float value) { if (controller) controller->setStepOffset(value); }, true, ImGui::FlagType::standard,
        {.speed = 0.01f, .min = 0.0f, .max = 1.5f}};
    ImGui::bynder_view<float> contactOffsetView{this, "Settings/Contact Offset",
        [this] { return controller ? controller->getContactOffset() : contactOffset; },
        [this](float value) { SetContactOffsetKeepingPosition(value); }, true, ImGui::FlagType::standard,
        {.speed = 0.01f, .min = 0.001f, .max = 1.0f}};
    // slopeLimitはcosで持つので度に変換
    ImGui::bynder_view<float> slopeLimitView{this, "Settings/Slope Limit",
        [this] { return GetSlopeLimitDeg(); },
        [this](float value) { if (controller) controller->setSlopeLimit(cosf(RAD(value))); }, true, ImGui::FlagType::degrees,
        {.speed = 0.5f, .min = 0.0f, .max = 90.0f}};

public:
    SETTER(useGravity)
    SETTER(pushable)
};
