#include "Camera.h"
#include "Core/Foundation/MathUtil.h"

#include "Core/Object/Object.h"
#include "Core/Object/Transform.h"
#include "Gameplay/Actor/Actor.h"
#include "Physics/Core/PhysicsComponent.h"
#include "Physics/Core/PhysicsManager.h"

namespace
{
	// 視界を遮るのは地形とProp
	class VisibilityFilter : public physx::PxQueryFilterCallback
	{
	public:
		VisibilityFilter(const Object* target, const Object* cameraOwner) : target(target), cameraOwner(cameraOwner)
		{
		}

		physx::PxQueryHitType::Enum preFilter(const physx::PxFilterData&, const physx::PxShape* shape,
			const physx::PxRigidActor* actor, physx::PxHitFlags&) override
		{
			// トリガーは無視
			if (!shape || !actor || (shape->getFlags() & physx::PxShapeFlag::eTRIGGER_SHAPE))
				return physx::PxQueryHitType::eNONE;

			const auto* collider = static_cast<const PhysicsComponent*>(shape->userData);
			if (collider && (!PhysicsComponent::IsLive(collider) || !collider->Is_active()))
				return physx::PxQueryHitType::eNONE;

			// 自分と対象は無視
			const Object* object = collider ? collider->Get_owner() : static_cast<const Object*>(actor->userData);
			if (object &&
				(object == target || object == cameraOwner || !object->Is_active() || object->IsPendingDestroy()))
				return physx::PxQueryHitType::eNONE;

			const bool blocksView = actor->is<physx::PxRigidStatic>() ||
									(collider && collider->Get_layerId() == propLayer) ||
									(object && object->CompareTag("Prop"));
			return blocksView ? physx::PxQueryHitType::eBLOCK : physx::PxQueryHitType::eNONE;
		}

		physx::PxQueryHitType::Enum postFilter(const physx::PxFilterData&, const physx::PxQueryHit&,
			const physx::PxShape*, const physx::PxRigidActor*) override
		{
			return physx::PxQueryHitType::eBLOCK;
		}

	private:
		const Object* target;
		const Object* cameraOwner;
		const LayerId propLayer = Layers::Get("Prop");
	};
}

Camera::Camera(Object* owner, int priority) : Component(owner), priority(priority), normalizedPriority(priority)
{
	// 画角、アスペクト比、near、far
	SetPerspectiveFov(DirectX::XMConvertToRadians(45), 1280.0f / 720.0f, 0.1f, 1000.0f);

	eye = {0, 0, -5};
	focus = Vector3::Zero;
	up = Vector3::Up;
	front = Vector3::UnitZ;
	right = Vector3::Right;
	view = DirectX::XMMatrixLookAtLH(eye, focus, up);
}

void Camera::OnAwake()
{
	if (!viewConfigured) SetLookAt(eye, focus, up);
}

void Camera::SetLookAt(const Vector3& eye, const Vector3& focus, const Vector3& up)
{
	// OnAwakeでの上書き防止
	viewConfigured = true;
	view =DirectX::XMMatrixLookAtLH(eye, focus, up);

	// 向きを更新
	const Matrix world = DirectX::XMMatrixInverse(nullptr, view);
	UpdateAxes(world);

	this->eye = eye;
	this->focus = focus;
	focusDistance = Vector3::Distance(eye, focus);

	// Actorにも反映
	auto* actor = dynamic_cast<Actor*>(owner);
	if (!actor) return;

	Transform* transform = actor->Get_transform();
	transform->SetPosition(eye);
	transform->SetRotation(Quaternion::CreateFromRotationMatrix(world));
	transformPosition = transform->position;
	transformRotation = transform->rotation;
}

// Actorが動いたら追従
void Camera::SyncTransform() const
{
	const auto* actor = dynamic_cast<const Actor*>(owner);
	if (!actor) return;

	const Transform* transform = actor->Get_transform();
	if (transform->position == transformPosition && transform->rotation == transformRotation) return;

	UpdateAxes(Matrix::CreateFromQuaternion(transform->rotation));
	eye = transform->position;
	focus = eye + front * focusDistance;
	view = DirectX::XMMatrixLookAtLH(eye, focus, up);
	transformPosition = transform->position;
	transformRotation = transform->rotation;
}

// 右、上、前
void Camera::UpdateAxes(const Matrix& world) const
{
	right = {world._11, world._12, world._13};
	up = {world._21, world._22, world._23};
	front = {world._31, world._32, world._33};
}

void Camera::SetPerspectiveFov(float fovY, float aspect, float nearZ, float farZ)
{
	// 手動のFOV優先
	verticalFov = fovOverride > 0.0f ? fovOverride : fovY;
	aspectRatio = aspect;
	nearClip = nearZ;
	farClip = farZ;
	projection = DirectX::XMMatrixPerspectiveFovLH(verticalFov, aspect, nearZ, farZ);
}

// 画面内か(遮蔽物は見ない)
bool Camera::IsInView(const Vector3& position, float radius) const
{
	if (!MathUtil::IsFinite(position) ||
		!std::isfinite(radius) || radius < 0.0f)
		return false;

	const Matrix vp = GetView() * Get_projection();
	const Vector4 x(vp._11, vp._21, vp._31, vp._41);
	const Vector4 y(vp._12, vp._22, vp._32, vp._42);
	const Vector4 z(vp._13, vp._23, vp._33, vp._43);
	const Vector4 w(vp._14, vp._24, vp._34, vp._44);

	// 左、右、下、上、手前、奥
	const Vector4 planes[] = {w + x, w - x, w + y, w - y, z, w - z};
	for (const Vector4& plane : planes)
	{
		const Vector3 normal(plane.x, plane.y, plane.z);
		if (normal.Dot(position) + plane.w < -radius * normal.Length()) return false;
	}

	return true;
}

// 対象が見えるか
bool Camera::IsVisible(const Object& target, const Vector3& centerOffset, float radius) const
{
	const auto* actor = dynamic_cast<const Actor*>(&target);
	if (!actor) return false;

	const Transform* transform = actor->Get_transform();

	// スケール反映
	const Vector3 center =Vector3::Transform(centerOffset, transform->GetMatrix());
	const Vector3& scale = transform->scale;
	radius *= std::max({fabsf(scale.x), fabsf(scale.y), fabsf(scale.z)});
	if (!IsInView(center, radius)) return false;

	// どこか一部でも見えればOK
	const Vector3 offsets[] = {Vector3::Zero, Vector3::UnitX, -Vector3::UnitX, Vector3::UnitY, -Vector3::UnitY,
		Vector3::UnitZ, -Vector3::UnitZ};
	for (const Vector3& offset : offsets)
	{
		if (IsVisible(center + offset * radius * 0.7f, &target)) return true;
	}

	return false;
}

// 点が見えるか
bool Camera::IsVisible(const Vector3& position, const Object* target) const
{
	if (!IsInView(position)) return false;

	const Vector3& origin = GetEye();
	Vector3 direction = position - origin;
	const float distance = direction.Length();
	if (distance <= 0.001f) return true;
	direction /= distance;

	physx::PxScene* scene = PhysicsManager::Instance().GetSceneContext().Get_scene();
	if (!scene) return false;

	VisibilityFilter filter(target, owner);
	physx::PxQueryFilterData query;
	query.flags = physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER;
	physx::PxRaycastBuffer hit;

	// 当たらなければ見えてる
	bool res = !scene->raycast(
		{ origin.x, origin.y, origin.z },
		{ direction.x, direction.y, direction.z },
		distance,
		hit,
		physx::PxHitFlag::eDEFAULT | physx::PxHitFlag::eMESH_BOTH_SIDES,
		query,
		&filter
	);
	return res;
}
