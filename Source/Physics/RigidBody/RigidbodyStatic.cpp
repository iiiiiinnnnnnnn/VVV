#include "RigidbodyStatic.h"
#include "Gameplay/Stage/Stage.h"
#include "Gameplay/Actor/Actor.h"

RigidbodyStatic::~RigidbodyStatic()
{
    if (!rb) return;

    if (PxScene* scene = rb->getScene())
    {
        scene->removeActor(*rb);
    }

    rb->release();
    rb = nullptr;
}

void RigidbodyStatic::OnAwake()
{
    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    auto* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    _ASSERT_EXPR(transform, "Rigidbody needs transform");

    rb = PhysicsManager::Instance().CreateStatic(transform->GetMatrix());

    rb->userData = owner;
    PhysicsManager::Instance().GetSceneContext().Get_scene()->addActor(*rb);
}

void RigidbodyStatic::OnEnabled()
{
    if (rb && rb->getScene() == nullptr)
    {
        PhysicsManager::Instance().GetSceneContext().Get_scene()->addActor(*rb);
    }
}

void RigidbodyStatic::OnDisabled()
{
    if (rb && rb->getScene() != nullptr)
    {
        PhysicsManager::Instance().GetSceneContext().Get_scene()->removeActor(*rb);
    }
}

void RigidbodyStatic::SetPosition(const Vector3& pos)
{
	if (!rb) return;

    PxTransform t = rb->getGlobalPose();
    t.p = { pos.x, pos.y, pos.z };
    rb->setGlobalPose(t);
}

void RigidbodyStatic::SetPosition(float x, float y, float z)
{
    SetPosition(Vector3(x, y, z));
}

void RigidbodyStatic::SetRotation(const Quaternion& rot)
{
	if (!rb) return;

    PxTransform t = rb->getGlobalPose();
    t.q = { rot.x, rot.y, rot.z, rot.w };
    rb->setGlobalPose(t);
}

void RigidbodyStatic::SetRotation(float x, float y, float z, float w)
{
	SetRotation(Quaternion(x, y, z, w));
}

void RigidbodyStatic::SetRotation(float yaw, float pitch, float roll)
{
    SetRotation(Quaternion::CreateFromYawPitchRoll(yaw, pitch, roll));
}