#include "CapsuleCollider.h"

#include "Rendering/Core/RenderContext.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "Rendering/Core/Graphics.h"
#include "IconsFontAwesome5.h"

CapsuleCollider::CapsuleCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, float radius, float height, PxMaterial* material)
    : CapsuleCollider(
    owner,
    layerId,
    rigidbody,
    radius,
    height,
    Vector3::Zero,
    material)
{
}

CapsuleCollider::CapsuleCollider(
    Object* owner,
    LayerId layerId,
    Rigidbody* rigidbody,
    float radius,
    float height,
    const Vector3& localPosition,
    PxMaterial* material)
    : PhysicsComponent(owner, layerId)
    , rigidbody(rigidbody)
    , material(material)
    , radius(radius)
    , height(height)
    , localPosition(localPosition)
{
}

void CapsuleCollider::OnAwake()
{
    if (!material) material = PhysicsManager::Instance().Get_gDefaultMaterial();
    if (rigidbody) rigidbody->Awake();
    UpdateShape();
}

PxTransform CapsuleCollider::MakeLocalPose() const
{
    return PxTransform(
        PxVec3(localPosition.x, localPosition.y, localPosition.z),
        PxQuat(DirectX::XM_PIDIV2, PxVec3(0, 0, 1))
    );
}

void CapsuleCollider::Render(const RenderContext& rc)
{
	if (!showDebug) return;

    PxTransform pose =
        rigidbody->GetRigidActor()->getGlobalPose() *
        MakeLocalPose();

    Game::Graphics::Instance().GetShapeRenderer()->DrawCapsule(
        Conv::ToMatrix(pose),
        radius,
        height,
        {0.0f, 1.0f, 0.0f, 1.0f});
}

void CapsuleCollider::UpdateShape()
{
    if (!rigidbody) return;

    PxRigidActor* rigidActor = rigidbody->GetRigidActor();
    if (!rigidActor) return;

    PxPhysics* physics = PhysicsManager::Instance().Get_gPhysics();

    // 古いシェイプを削除
    if (shape)
    {
        rigidActor->detachShape(*shape);
        shape->release();
        shape = nullptr;
    }

    // 新しいシェイプを生成
    shape = physics->createShape(
        PxCapsuleGeometry(radius, height * 0.5f), *material);
    shape->userData = this;
    shape->setLocalPose(MakeLocalPose());

    // ownerのlayerをシェイプに反映
    PhysicsManager::SetLayerToShape(shape, layerId);
    rigidActor->attachShape(*shape);
}
