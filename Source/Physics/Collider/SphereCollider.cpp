#include "SphereCollider.h"

#include "Rendering/Core/RenderContext.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "Rendering/Core/Graphics.h"
#include "IconsFontAwesome5.h"

SphereCollider::SphereCollider(Object* owner, LayerId layerId, Rigidbody* rigidbody, float radius, PxMaterial* material)
    : SphereCollider(owner, layerId, rigidbody, radius, Vector3(0, radius, 0), material)
{
}

SphereCollider::SphereCollider(
    Object* owner,
    LayerId layerId,
    Rigidbody* rigidbody,
    float radius,
    const Vector3& localPosition,
    PxMaterial* material)
    : PhysicsComponent(owner, layerId)
    , rigidbody(rigidbody)
    , material(material)
    , radius(radius)
    , localPosition(localPosition)
{
}

void SphereCollider::OnAwake()
{
    if (!material) material = PhysicsManager::Instance().Get_gDefaultMaterial();
    if (rigidbody) rigidbody->Awake();
    UpdateShape();
}

PxTransform SphereCollider::MakeLocalPose() const
{
    return PxTransform(PxVec3(localPosition.x, localPosition.y, localPosition.z));
}

void SphereCollider::Render(const RenderContext& rc)
{
	if (!showDebug) return;

    PxTransform pose =
        rigidbody->GetRigidActor()->getGlobalPose() *
        MakeLocalPose();

    Game::Graphics::Instance().GetShapeRenderer()->DrawSphere(
        Conv::ToVector3(pose.p), radius, { 0.0f, 1.0f, 0.0f, 1.0f });
}

void SphereCollider::UpdateShape()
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
        PxSphereGeometry(radius), *material);
    shape->userData = this;
    shape->setLocalPose(MakeLocalPose());

    // ownerのlayerをシェイプに反映
    PhysicsManager::SetLayerToShape(shape, layerId);
    rigidActor->attachShape(*shape);
}
