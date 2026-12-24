#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "CameraController.h"
#include "Gameplay/Player/Player.h"

class Actor;

class ThirdPersonCameraController : public CameraController
{
public:
	ThirdPersonCameraController(Object* owner, Player* chara);

	void SyncCameraToController(const Camera& camera) override { }
	void SyncControllerToCamera(Camera& camera) override;
	void UpdateCamera() override;
	void OnFocusLost() override;
	void OnDrawGUI() override;

	float GetCameraYaw() const
	{
		return -angleY;
	}
	float GetSensitivityScale() const
	{
		return mouseSensX / 0.005f;
	}
	void SetSensitivityScale(float scale)
	{
		scale = std::clamp(scale, 0.4f, 2.0f);
		mouseSensX = 0.005f * scale;
		mouseSensY = 0.003f * scale;
	}
	void RequestSkillFocus(float duration);
	void RequestBossDefeatFocus(Actor* target, float duration);
	void RequestAlignToPlayerForward();

protected:
	// プレイ中のカーソル解放はScene側で管理するため、ImGuiの残留フォーカスでは止めない
	bool BlocksOnImGuiFocus() const override
	{
		return false;
	}

private:
	float UpdateSkillFocus();
	void ApplyBossDefeatFocus(Vector3& eyePosition, Vector3& focusPosition, float& fov);
	void ResolveCollision(Camera& camera) const;

	// 参照先
	Player* character;

	// 追従
	bool initialized = false;
	Vector3 currentFocus = Vector3::Zero;
	float currentArmLength = 11.0f;
	ImGui::bynder_float armLength{this, "三人称カメラ/追従/腕の長さ", 3.55f, true, ImGui::FlagType::standard};
	float minArmLength = 0.5f;
	float maxArmLength = 50.0f;
	ImGui::bynder_float heightOffset{this, "三人称カメラ/追従/注視点の高さ", 1.3f, true, ImGui::FlagType::standard};
	ImGui::bynder_float followSpeed{this, "三人称カメラ/追従/追従速度", 3.7f, true, ImGui::FlagType::standard};

	// マウス感度
	float mouseSensX = 0.005f;
	float mouseSensY = 0.003f;
	// 感度は設定画面からも変わるので保存しない
	ImGui::bynder_view<float> sensXView{this, "Sens X", mouseSensX, true, ImGui::FlagType::standard, {.speed = 0.0005f, .min = 0.0001f, .max = 0.01f}};
	ImGui::bynder_view<float> sensYView{this, "Sens Y", mouseSensY, true, ImGui::FlagType::standard, {.speed = 0.0005f, .min = 0.0001f, .max = 0.01f}};

	// 走り
	ImGui::bynder_float sprintArmExtension{this, "三人称カメラ/走り/伸ばす長さ", 2.0f, true, ImGui::FlagType::standard};
	ImGui::bynder_float sprintArmSpeed{this, "三人称カメラ/走り/伸びる速さ", 5.5f, true, ImGui::FlagType::standard};

	// スキル演出
	Countdown skillFocusTimer{ 0.0f };
	float skillFocusDuration = 0.0f;
	ImGui::bynder_float skillFocusArmLength{this, "三人称カメラ/スキル演出/腕の長さ", 4.5f, true, ImGui::FlagType::standard};
	ImGui::bynder_float skillFocusFovOffset{this, "三人称カメラ/スキル演出/FOVの変化", -6.0f, true, ImGui::FlagType::degrees};

	// ボス撃破演出
	Actor* bossDefeatTarget = nullptr;
	Countdown bossDefeatFocusTimer{ 0.0f };
	float bossDefeatFocusDuration = 0.0f;

	// ボスジャンプ
	bool bossJumping = false;
	float bossJumpFOVOffset = 0.0f;
	const float BossJumpFOVMaxOffset = 20.0f;

	// レンズ
	const float FOV_DEFAULT = 85.0f;
	ImGui::bynder_float fovYDegrees{this, "三人称カメラ/レンズ/FOV", FOV_DEFAULT, true, ImGui::FlagType::degrees};
	float aspectRatio = 1280.0f / 720.0f;
	ImGui::bynder_float nearClip{this, "三人称カメラ/レンズ/ニアクリップ", 0.1f, true, ImGui::FlagType::standard};
	ImGui::bynder_float farClip{this, "三人称カメラ/レンズ/ファークリップ", 1000.0f, true, ImGui::FlagType::standard};

	// 当たり判定
	ImGui::bynder_float cameraCollisionRadius{this, "三人称カメラ/当たり判定/半径", 0.25f, true, ImGui::FlagType::standard};

public:
	SETTER(character)
	SETTER(bossJumping)
};
