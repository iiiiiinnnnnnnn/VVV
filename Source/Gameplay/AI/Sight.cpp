#include "Sight.h"

#include "Gameplay/Actor/Actor.h"
#include "Physics/Core/PhysicsManager.h"
#include "Rendering/Core/Graphics.h"

Sight::Result Sight::Check(const Actor& owner, const Actor* target, const Settings& settings)
{
	Vector3 forward = owner.transform.GetForward();
	Vector3 right = owner.transform.GetRight();
	Vector3 up = Vector3::TransformNormal(Vector3::Up, Matrix::CreateFromQuaternion(owner.transform.rotation));
	if (forward.LengthSquared() <= eps) forward = Vector3::UnitZ;
	if (right.LengthSquared() <= eps) right = Vector3::UnitX;
	if (up.LengthSquared() <= eps) up = Vector3::UnitY;
	forward.Normalize();
	right.Normalize();
	up.Normalize();

	Result result;
	result.start = owner.transform.position + up * settings.height;
	result.end = result.start + forward * settings.length;
	if (!target) return result;

	const Vector3 targetPoint = target->transform.position + Vector3::Up * settings.targetHeight;
	Vector3 toTarget = targetPoint - result.start;
	const float distance = toTarget.Length();
	if (distance <= eps)
	{
		result.inAngle = true;
		result.visible = true;
		result.end = targetPoint;
		return result;
	}

	// 視野角
	const float forwardDistance = toTarget.Dot(forward);
	const float rightDistance = toTarget.Dot(right);
	const float upDistance = toTarget.Dot(up);
	const float horizontalDistance = sqrtf(forwardDistance * forwardDistance + rightDistance * rightDistance);
	const float horizontalAngle = DEG(atan2f(rightDistance, forwardDistance));
	const float verticalAngle = DEG(atan2f(upDistance, horizontalDistance));
	const float horizontalHalfFov = std::clamp(settings.horizontalFov, 1.0f, 179.0f) * 0.5f;
	const float verticalHalfFov = std::clamp(settings.verticalFov, 1.0f, 179.0f) * 0.5f;

	result.inAngle = forwardDistance > 0.0f && distance <= settings.length &&
					 fabsf(horizontalAngle) <= horizontalHalfFov && fabsf(verticalAngle) <= verticalHalfFov;
	if (!result.inAngle) return result;

	// 遮蔽物
	toTarget /= distance;
	result.end = targetPoint;
	PhysicsManager::PhysicsRaycastHit hit;
	if (!PhysicsManager::Instance().Raycast(
			result.start, toTarget, distance + 0.25f, hit, Layers::Get("Enemy"), &owner))
		return result;

	result.hit = true;
	result.end = hit.position;
	result.visible = hit.layerId == Layers::Get("Player");
	return result;
}

void Sight::DrawDebug(const Actor& owner, const Settings& settings, const Result& result)
{
	auto* shapeRenderer = Game::Graphics::Instance().GetShapeRenderer();
	PrimitiveRenderer* primitiveRenderer = Game::Graphics::Instance().GetPrimitiveRenderer();
	const Color white(1.0f, 1.0f, 1.0f, 1.0f);

	// 視野の四角すい
	const float length = settings.length;
	const float halfWidth = tanf(RAD(std::clamp(settings.horizontalFov, 1.0f, 179.0f) * 0.5f)) * length;
	const float halfHeight = tanf(RAD(std::clamp(settings.verticalFov, 1.0f, 179.0f) * 0.5f)) * length;
	const Matrix rotation = Matrix::CreateFromQuaternion(owner.transform.rotation);

	Vector3 corners[4] = {{-halfWidth, -halfHeight, length}, {halfWidth, -halfHeight, length},
		{halfWidth, halfHeight, length}, {-halfWidth, halfHeight, length}};
	for (Vector3& corner : corners) corner = result.start + Vector3::TransformNormal(corner, rotation);

	for (int index = 0; index < 4; ++index)
	{
		primitiveRenderer->DrawLine(result.start, corners[index], white, white);
		primitiveRenderer->DrawLine(corners[index], corners[(index + 1) % 4], white, white);
	}

	// 視線
	primitiveRenderer->DrawLine(result.start, result.end, white, white);
	if (result.hit) shapeRenderer->DrawSphere(result.end, 0.1f, white);
}
