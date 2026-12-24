#pragma once


#include "Physics/Core/CollidersDef.h"

class VMDLModel;

class MeshCollider : public PhysicsComponent
{
public:
    MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, PxMaterial* material = nullptr);
    MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, const Vector3& localScale, PxMaterial* material = nullptr);
    MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, bool useConvex, unsigned int quantizedCount = 32, PxMaterial* material = nullptr);
    MeshCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, std::shared_ptr<VMDLModel> model, const Vector3& localScale, bool useConvex, unsigned int quantizedCount = 32, PxMaterial* material = nullptr);

    void OnAwake() override;
    void Update() override;
    void Render(const RenderContext& rc) override;
	void UpdateShape();
    void SetLocalScale(const Vector3& scale);
    void SetCollisionEnabled(bool enabled);
	void SetTrigger(bool trigger);
	const char* GetDebugName() const override { return ICON_FA_SHAPES " メッシュコライダー"; }

    void SetSimulationIgnoredLayers(PxU32 mask);
    bool GetBounds(Vector3& center, Vector3& size) const;
    Vector3 GetWorldPosition() const;
private:
    void DetachShapes();
    Matrix MakeLocalVertexTransform(const Matrix& nodeTransform) const;

    Rigidbody* rigidbody = nullptr;
    PxMaterial* material = nullptr;
    std::shared_ptr<VMDLModel> model;

    Vector3 localScale = Vector3::One;
    Vector3 appliedOwnerScale = Vector3::One;
    float appliedModelScale = 1.0f;
    PxU32 simulationIgnoredLayers = 0;
    bool useConvex = false;
    bool collisionEnabled = true;
	bool isTrigger = false;
    unsigned int quantizedCount = 32;

    // インスペクタ
    ImGui::bynder_text shapeText{this, "形状", [this] { return useConvex ? std::format("ConvexMesh (Quantized Count: {})", quantizedCount) : std::string("TriangleMesh"); }};
};
