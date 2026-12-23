#include "BoneFollower.h"

#include "Gameplay/Actor/Actor.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "IconsFontAwesome5.h"

BoneFollower::BoneFollower(
	Object* owner, VMDLModel* targetModel, const std::string& targetNodeName, const Transform& offset)
	: Component(owner), offset(offset)
{
	Set_target(targetModel, targetNodeName);
}

BoneFollower::BoneFollower(Object* owner, VMDLModel* targetModel, int targetNodeIndex, const Transform& offset)
	: Component(owner), offset(offset)
{
	Set_target(targetModel, targetNodeIndex);
}

void BoneFollower::OnAwake()
{
	ApplyFollow();
}

void BoneFollower::OnUpdate()
{
	ApplyFollow();
}

void BoneFollower::OnDrawGUI()
{
	ImGui::Text("Target Node: [%d]%s", targetNodeIndex, targetNodeName.c_str());
	offset.DrawGUI();
}

void BoneFollower::Set_target(VMDLModel* targetModel, const std::string& targetNodeName)
{
	this->targetModel = targetModel;
	this->targetNodeName = targetNodeName;
	targetNodeIndex = targetModel ? targetModel->GetNodeIndex(targetNodeName.c_str()) : -1;
}

void BoneFollower::Set_target(VMDLModel* targetModel, int targetNodeIndex)
{
	this->targetModel = targetModel;
	this->targetNodeIndex = targetNodeIndex;
	targetNodeName.clear();

	if (!targetModel) return;

	const std::vector<VMDLModel::Node>& nodes = targetModel->Get_nodes();
	if (targetNodeIndex < 0 || targetNodeIndex >= static_cast<int>(nodes.size())) return;

	targetNodeName = nodes[targetNodeIndex].name;
}

void BoneFollower::Set_offset(const Vector3& position, const Quaternion& rotation, const Vector3& scale)
{
	offset.position = position;
	offset.rotation = rotation;
	offset.scale = scale;
}

void BoneFollower::ApplyFollow()
{
	Actor* ownerActor = dynamic_cast<Actor*>(owner);
	if (!ownerActor || !targetModel) return;

	const std::vector<VMDLModel::Node>& nodes = targetModel->Get_nodes();
	if (targetNodeIndex < 0 || targetNodeIndex >= static_cast<int>(nodes.size())) return;

	Vector3 targetScale;
	Quaternion targetRotation;
	Vector3 targetPosition;
	Matrix targetWorldTransform = nodes[targetNodeIndex].worldTransform;
	targetWorldTransform.Decompose(targetScale, targetRotation, targetPosition);

	Matrix targetTransform = Matrix::CreateScale(targetScale) * Matrix::CreateFromQuaternion(targetRotation) *
							 Matrix::CreateTranslation(targetPosition);
	Matrix worldTransform = offset.GetMatrix() * targetTransform;

	worldTransform.Decompose(
		ownerActor->transform.scale, ownerActor->transform.rotation, ownerActor->transform.position);

	SyncRigidbody(ownerActor);
}

void BoneFollower::SyncRigidbody(Actor* ownerActor)
{
	Rigidbody* rb = ownerActor->GetComponent<Rigidbody>();
	if (!rb) return;

	rb->SetPosition(ownerActor->transform.position);
	rb->SetRotation(ownerActor->transform.rotation);

	RigidbodyDynamic* dynamicRb = dynamic_cast<RigidbodyDynamic*>(rb);
	if (dynamicRb) dynamicRb->SetVelocity(Vector3::Zero);
}
