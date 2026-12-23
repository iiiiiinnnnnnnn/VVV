#include "RigidbodyDynamic.h"
#include "Gameplay/Stage/Stage.h"
#include "Gameplay/Actor/Actor.h"

RigidbodyDynamic::~RigidbodyDynamic()
{
    if (!rb) return;

    if (PxScene* scene = rb->getScene())
    {
        scene->removeActor(*rb);
    }

    rb->release();
    rb = nullptr;
}

void RigidbodyDynamic::OnAwake()
{
    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    auto* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    _ASSERT_EXPR(transform, "Rigidbody needs transform");

    rb = PhysicsManager::Instance().CreateDynamic(transform->GetMatrix());

    rb->userData = owner;
	SetKinematic(isKinematic);
    if (maxDepenetrationVelocity >= 0.0f)
        rb->setMaxDepenetrationVelocity(maxDepenetrationVelocity);
    PhysicsManager::Instance().GetSceneContext().Get_scene()->addActor(*rb);
}

void RigidbodyDynamic::OnEnabled()
{
    if (rb && rb->getScene() == nullptr)
    {
        PhysicsManager::Instance().GetSceneContext().Get_scene()->addActor(*rb);
    }
}

void RigidbodyDynamic::OnDisabled()
{
    if (rb && rb->getScene() != nullptr)
    {
        PhysicsManager::Instance().GetSceneContext().Get_scene()->removeActor(*rb);
    }
}

void RigidbodyDynamic::OnUpdate()
{
    if (rb->getRigidBodyFlags() & PxRigidBodyFlag::eKINEMATIC) return;

    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    Transform* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    if (!transform) return;

    PxTransform pose = rb->getGlobalPose();
    transform->SetPosition(Vector3(pose.p.x, pose.p.y, pose.p.z));
    transform->SetRotation(Quaternion(pose.q.x, pose.q.y, pose.q.z, pose.q.w));
}

void RigidbodyDynamic::OnLateUpdate()
{
    if (!(rb->getRigidBodyFlags() & PxRigidBodyFlag::eKINEMATIC)) return;

    auto* transformActor = dynamic_cast<Actor*>(owner);
    auto* transformStage = dynamic_cast<Stage*>(owner);
    Transform* transform = transformActor ? transformActor->Get_transform()
        : transformStage ? transformStage->Get_transform() : nullptr;
    SetPosition(transform->position);
    SetRotation(transform->rotation);
}

void RigidbodyDynamic::OnDrawGUI()
{
    if (rb)
    {
        if (ImGui::Button("Reset Velocity"))
        {
            rb->setLinearVelocity({0, 0, 0});
            rb->setAngularVelocity({0, 0, 0});
        }
    }
}

void RigidbodyDynamic::SetPosition(const Vector3& pos)
{
	if (!rb) return;

    PxTransform t = rb->getGlobalPose();
    t.p = { pos.x, pos.y, pos.z };
    rb->setGlobalPose(t);
}

void RigidbodyDynamic::SetPosition(float x, float y, float z)
{
    SetPosition(Vector3(x, y, z));
}

void RigidbodyDynamic::SetRotation(const Quaternion& rot)
{
	if (!rb) return;

    PxTransform t = rb->getGlobalPose();
    t.q = { rot.x, rot.y, rot.z, rot.w };
    rb->setGlobalPose(t);
}

void RigidbodyDynamic::SetRotation(float x, float y, float z, float w) {
	SetRotation(Quaternion(x, y, z, w));
}

void RigidbodyDynamic::SetRotation(float yaw, float pitch, float roll) {
	SetRotation(Quaternion::CreateFromYawPitchRoll(yaw, pitch, roll));
}

void RigidbodyDynamic::SetKinematic(bool isKinematic)
{
	this->isKinematic = isKinematic;
	if (!rb) return;

    PxRigidDynamic* dynamic = rb->is<PxRigidDynamic>();
    if (dynamic)
    {
        if (isKinematic)
        {
            dynamic->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, true);
            dynamic->setRigidBodyFlag(PxRigidBodyFlag::eUSE_KINEMATIC_TARGET_FOR_SCENE_QUERIES, true);
        }
        else
        {
            dynamic->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, false);
            dynamic->setRigidBodyFlag(PxRigidBodyFlag::eUSE_KINEMATIC_TARGET_FOR_SCENE_QUERIES, false);
        }
    }
}

void RigidbodyDynamic::SetMaxDepenetrationVelocity(float velocity)
{
    maxDepenetrationVelocity = velocity;
    if (rb) rb->setMaxDepenetrationVelocity(velocity);
}

void RigidbodyDynamic::AddForce(const Vector3& force)
{
    static_cast<PxRigidDynamic*>(rb)->addForce({ force.x, force.y, force.z });
}

void RigidbodyDynamic::SetVelocity(const Vector3& v)
{
	if (!rb) return;

	static_cast<PxRigidDynamic*>(rb)->setLinearVelocity({ v.x, v.y, v.z });
}

void RigidbodyDynamic::SetAngularVelocity(const Vector3& v)
{
	if (!rb) return;

	static_cast<PxRigidDynamic*>(rb)->setAngularVelocity({ v.x, v.y, v.z });
}
