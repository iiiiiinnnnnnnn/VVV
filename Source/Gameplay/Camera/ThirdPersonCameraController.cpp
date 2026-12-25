#include "ThirdPersonCameraController.h"

#include <InputKit/InputKit.h>

#include "Application/Time/GameTime.h"
#include "Core/Foundation/Easing.h"
#include "Gameplay/Scene/CameraEffectController.h"
#include "Gameplay/Actor/Actor.h"
#include "Gameplay/Actor/CrystalPart.h"
#include "Physics/Core/PhysicsComponent.h"

namespace
{
	// カメラ衝突判定フィルター
	class CameraCollisionFilter : public PxQueryFilterCallback
	{
	public:
		CameraCollisionFilter(const Object* player) : player(player)
		{
		}

		PxQueryHitType::Enum preFilter(
			const PxFilterData&, const PxShape* shape, const PxRigidActor* actor, PxHitFlags&) override
		{
			// トリガーは無視
			if (!shape || !actor || (shape->getFlags() & PxShapeFlag::eTRIGGER_SHAPE)) return PxQueryHitType::eNONE;

			const auto* collider = static_cast<const PhysicsComponent*>(shape->userData);
			if (collider && (!PhysicsComponent::IsLive(collider) || !collider->Is_active())) return PxQueryHitType::eNONE;

			const Object* owner = collider ? collider->Get_owner() : static_cast<const Object*>(actor->userData);
			if (owner && (owner == player || !owner->Is_active() || owner->IsPendingDestroy()))
				return PxQueryHitType::eNONE;
			if (dynamic_cast<const CrystalPart*>(owner)) return PxQueryHitType::eNONE;

			// 破片、攻撃判定、草はすり抜ける
			if (collider)
			{
				const auto& layerName = PhysicsLayerManager::Instance().GetLayerName(collider->Get_layerId());
				if (layerName == "CrystalPart" || layerName.find("Atk") != std::string::npos ||
					layerName == "DestroyGrass" || layerName == "GrassMap")
					return PxQueryHitType::eNONE;
			}
			if (actor->is<PxRigidStatic>()) return PxQueryHitType::eBLOCK;

			if ((collider && collider->Get_layerId() == propLayer) || (owner && owner->CompareTag("Prop")))
				return PxQueryHitType::eBLOCK;
			return PxQueryHitType::eNONE;
		}

		PxQueryHitType::Enum postFilter(
			const PxFilterData&, const PxQueryHit&, const PxShape*, const PxRigidActor*) override
		{
			return PxQueryHitType::eBLOCK;
		}

	private:
		const Object* player;
		const LayerId propLayer = Layers::Get("Prop");
	};

	float SmoothStep(float t)
	{
		return t * t * (3.0f - 2.0f * t);
	}
}

ThirdPersonCameraController::ThirdPersonCameraController(Object* owner, Player* character) : CameraController(owner)
{
	Set_character(character);
}

void ThirdPersonCameraController::RequestSkillFocus(float duration)
{
	if (duration <= 0.0f) return;

	skillFocusDuration = duration;
	skillFocusTimer.Reset(duration);
}

void ThirdPersonCameraController::RequestBossDefeatFocus(Actor* target, float duration)
{
	if (!target || duration <= 0.0f) return;

	bossDefeatTarget = target;
	bossDefeatFocusDuration = duration;
	bossDefeatFocusTimer.Reset(duration);
}

void ThirdPersonCameraController::RequestAlignToPlayerForward()
{
	const Vector3 forward = character->transform.GetForward();
	RequestYawAlignment(-atan2f(forward.x, forward.z), 10.0f);
}

void ThirdPersonCameraController::SyncControllerToCamera(Camera& camera)
{
	const Vector3 targetFocus = character->transform.position + Vector3(0, heightOffset.get(), 0);
	const float skillWeight = UpdateSkillFocus();

	// 腕の長さ(走り中は伸ばし、スキル中は寄る)
	const float baseArmLength =
		std::clamp(armLength.get() + (character->Is_sprinting() ? sprintArmExtension.get() : 0.0f), minArmLength, maxArmLength);
	const float targetArmLength =
		std::lerp(baseArmLength, std::clamp(skillFocusArmLength.get(), minArmLength, maxArmLength), skillWeight);

	// 最初のフレーム
	if (!initialized)
	{
		currentArmLength = targetArmLength;
		currentFocus = targetFocus;
		initialized = true;
	}

	// 注視点と腕の長さを追従
	currentFocus =
		Vector3::Lerp(currentFocus, targetFocus, 1.0f - expf(-followSpeed.get() * Game::Time::deltaTime));
	const float armResponse = skillWeight > 0.0f ? 18.0f : sprintArmSpeed.get();
	currentArmLength +=
		(targetArmLength - currentArmLength) * (1.0f - expf(-armResponse * Game::Time::unscaledDeltaTime));

	// 角度は遅らせない
	const float sx = sinf(angleX);
	const float cx = cosf(angleX);
	const float sy = sinf(angleY);
	const float cy = cosf(angleY);
	Vector3 eyePosition =
		currentFocus + Vector3(cx * sy * currentArmLength, -sx * currentArmLength, cx * -cy * currentArmLength);
	Vector3 focusPosition = currentFocus;
	float fov = fovYDegrees.get();
	ApplyBossDefeatFocus(eyePosition, focusPosition, fov);

	// 揺れなどのエフェクト
	CameraEffectController::Update(camera, eyePosition, focusPosition, Vector3::Up);
	camera.SetPerspectiveFov(DirectX::XMConvertToRadians(fov + CameraEffectController::UpdateFovOffset() +
														 skillFocusFovOffset.get() * skillWeight + bossJumpFOVOffset),
		aspectRatio, nearClip.get(), farClip.get());

	// 揺れとFOVが決まってから押し戻す
	ResolveCollision(camera);
}

// スキル演出の強さ(0～1)
float ThirdPersonCameraController::UpdateSkillFocus()
{
	if (skillFocusTimer.Get_remaining() <= 0.0f || skillFocusDuration <= 0.0f) return 0.0f;

	const float elapsed = skillFocusDuration - skillFocusTimer.Get_remaining();
	const float fadeIn = std::clamp(elapsed / 0.12f, 0.0f, 1.0f);
	const float fadeOut = std::clamp(skillFocusTimer.Get_remaining() / 0.28f, 0.0f, 1.0f);
	skillFocusTimer.Update(Game::Time::unscaledDeltaTime);

	return SmoothStep(std::min(fadeIn, fadeOut));
}

// ボス撃破演出
void ThirdPersonCameraController::ApplyBossDefeatFocus(Vector3& eyePosition, Vector3& focusPosition, float& fov)
{
	if (!bossDefeatTarget || bossDefeatFocusTimer.Get_remaining() <= 0.0f || bossDefeatFocusDuration <= 0.0f) return;

	const float elapsed = bossDefeatFocusDuration - bossDefeatFocusTimer.Get_remaining();
	const float fadeIn = std::clamp(elapsed / 0.55f, 0.0f, 1.0f);
	const float fadeOut = std::clamp(bossDefeatFocusTimer.Get_remaining() / 0.9f, 0.0f, 1.0f);
	const float weight = SmoothStep(std::min(fadeIn, fadeOut));

	const Vector3 bossPosition = bossDefeatTarget->transform.position;
	Vector3 viewDirection = character->transform.position - bossPosition;
	viewDirection.y = 0.0f;
	if (viewDirection.LengthSquared() < 0.001f) viewDirection = Vector3::Backward;
	viewDirection.Normalize();

	// ゆっくり回り込む
	const float orbitAngle = std::min(elapsed * 0.16f, 0.75f);
	viewDirection = Vector3::TransformNormal(viewDirection, Matrix::CreateRotationY(orbitAngle));
	const Vector3 cinematicFocus = bossPosition + Vector3(0.0f, 2.6f, 0.0f);
	const Vector3 cinematicEye = cinematicFocus + viewDirection * 12.5f + Vector3(0.0f, 4.6f, 0.0f);
	eyePosition = Vector3::Lerp(eyePosition, cinematicEye, weight);
	focusPosition = Vector3::Lerp(focusPosition, cinematicFocus, weight);
	fov = std::lerp(fovYDegrees.get(), 41.0f, weight);

	bossDefeatFocusTimer.Update(Game::Time::unscaledDeltaTime);
	if (bossDefeatFocusTimer.Get_remaining() <= 0.0f) bossDefeatTarget = nullptr;
}

// 地形やPropにめり込まないようにする
void ThirdPersonCameraController::ResolveCollision(Camera& camera) const
{
	const Vector3 focusPosition = camera.GetFocus();
	Vector3 direction = camera.GetEye() - focusPosition;
	const float distance = direction.Length();
	PxScene* scene = PhysicsManager::Instance().GetSceneContext().Get_scene();
	if (!scene || distance <= 0.001f) return;

	direction /= distance;

	// 近クリップ面の角まで入る半径
	const float planeHeight = nearClip.get() / std::max(fabsf(camera.Get_projection()._22), 0.0001f);
	const float planeRadius =
		sqrtf(nearClip.get() * nearClip.get() + planeHeight * planeHeight * (1.0f + aspectRatio * aspectRatio));
	const float radius = std::max(cameraCollisionRadius.get(), planeRadius);

	CameraCollisionFilter collisionFilter(character);
	PxSweepBuffer hit;
	PxQueryFilterData filter;
	filter.flags = PxQueryFlag::eSTATIC | PxQueryFlag::eDYNAMIC | PxQueryFlag::ePREFILTER;
	if (!scene->sweep(PxSphereGeometry(radius),
			PxTransform(PxVec3(focusPosition.x, focusPosition.y, focusPosition.z)),
			PxVec3(direction.x, direction.y, direction.z), distance, hit,
			PxHitFlag::eDEFAULT | PxHitFlag::eMESH_BOTH_SIDES, filter, &collisionFilter) ||
		!hit.hasBlock)
		return;

	const float safeDistance = std::max(hit.block.distance - 0.03f, 0.0f);
	if (safeDistance > 0.001f)
		camera.SetLookAt(focusPosition + direction * safeDistance, focusPosition, Vector3::Up);
	else camera.SetLookAt(focusPosition, focusPosition - direction, Vector3::Up);
}

void ThirdPersonCameraController::UpdateCamera()
{
	// ボスジャンプ中はFOVを広げる
	const float fovTarget = bossJumping ? BossJumpFOVMaxOffset : 0.0f;
	const float fovBlend =
		Easing::Evaluate(std::clamp(Game::Time::unscaledDeltaTime * 3.0f, 0.0f, 1.0f), Easing::Type::OutQuad);
	bossJumpFOVOffset = std::lerp(bossJumpFOVOffset, fovTarget, fovBlend);
	if (fabsf(bossJumpFOVOffset - fovTarget) < 0.001f) bossJumpFOVOffset = fovTarget;

	InputKit::Mouse& mouse = InputKit::InputSystem::Instance().GetMouse();
	InputKit::GamePad& gamePad = InputKit::InputSystem::Instance().GetGamePad();
	mouse.SetCursorLock(true);
	mouse.SetCursorVisible(false);
	character->Set_isFirstPerson(false);

	// 撃破演出中は操作しない
	if (bossDefeatTarget && bossDefeatFocusTimer.Get_remaining() > 0.0f) return;

	constexpr float gamePadHorizontalSpeed = 2.8f;
	constexpr float gamePadVerticalSpeed = 2.2f;
	float moveX = mouse.GetAxisX() * mouseSensX;
	float moveY = mouse.GetAxisY() * mouseSensY;
	moveX += gamePad.GetAxisRX() * gamePadHorizontalSpeed * Game::Time::unscaledDeltaTime;
	moveY -= gamePad.GetAxisRY() * gamePadVerticalSpeed * Game::Time::unscaledDeltaTime;
	if (fabsf(moveX) > 0.0001f || fabsf(moveY) > 0.0001f) CancelYawAlignment();

	angleY -= moveX;
	if (angleY > DirectX::XM_PI) angleY -= DirectX::XM_2PI;
	if (angleY < -DirectX::XM_PI) angleY += DirectX::XM_2PI;
	UpdateYawAlignment(Game::Time::unscaledDeltaTime);

	angleX = std::clamp(angleX - moveY, DirectX::XMConvertToRadians(-60.0f), DirectX::XMConvertToRadians(70.0f));
}

void ThirdPersonCameraController::OnFocusLost()
{
	InputKit::Mouse& mouse = InputKit::InputSystem::Instance().GetMouse();
	mouse.SetCursorLock(false);
	mouse.SetCursorVisible(true);
}

void ThirdPersonCameraController::OnDrawGUI()
{
	// bynderには範囲指定が無いのでここで制限
	armLength = std::clamp(armLength.get(), minArmLength, maxArmLength);
	heightOffset = std::clamp(heightOffset.get(), 0.0f, 3.0f);
	followSpeed = std::clamp(followSpeed.get(), 1.0f, 30.0f);
	sprintArmExtension = std::clamp(sprintArmExtension.get(), 0.0f, 10.0f);
	sprintArmSpeed = std::clamp(sprintArmSpeed.get(), 0.1f, 30.0f);
	skillFocusArmLength = std::clamp(skillFocusArmLength.get(), minArmLength, maxArmLength);
	skillFocusFovOffset = std::clamp(skillFocusFovOffset.get(), -30.0f, 0.0f);
	fovYDegrees = std::clamp(fovYDegrees.get(), 10.0f, 120.0f);
	nearClip = std::clamp(nearClip.get(), 0.01f, 10.0f);
	farClip = std::clamp(farClip.get(), nearClip.get() + 1.0f, 10000.0f);
	cameraCollisionRadius = std::clamp(cameraCollisionRadius.get(), 0.05f, 1.0f);
}
