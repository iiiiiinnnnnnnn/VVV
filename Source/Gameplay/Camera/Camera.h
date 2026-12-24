#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"

class Camera : public Component
{
public:
	Camera(Object* owner, int priority = 0);
	void OnAwake() override;

	const char* GetDebugName() const override
	{
		return ICON_FA_VIDEO " カメラ";
	}

	// 指定方向を向く
	void SetLookAt(const Vector3& eye, const Vector3& focus, const Vector3& up);

	// パースペクティブ設定
	void SetPerspectiveFov(float fovY, float aspect, float nearZ, float farZ);

	float GetVerticalFovDegrees() const
	{
		return DirectX::XMConvertToDegrees(verticalFov);
	}
	void SetVerticalFovDegrees(float degrees)
	{
		// コントローラーが投影行列を更新しても、手動で指定した視野角を維持する
		fovOverride = RAD(std::clamp(degrees, 10.0f, 120.0f));
		SetPerspectiveFov(fovOverride, aspectRatio, nearClip, farClip);
	}

	// ビュー行列取得
	const Matrix& GetView() const
	{
		SyncTransform();
		return view;
	}

	// プロジェクション行列取得
	GETTER(projection)

	// ビュープロジェクション行列取得
	const Matrix& GetViewProjection() const
	{
		static Matrix viewProjection;
		viewProjection = GetView() * Get_projection();
		return viewProjection;
	}

	// ワールド座標の点、または球が視錐台に入っているか遮蔽物は考慮しない
	bool IsInView(const Vector3& position, float radius = 0.0f) const;

	// 点が画面内にあり、地形・Propに遮られていないかtarget自身は遮蔽物から除外する
	bool IsVisible(const Vector3& position, const Object* target = nullptr) const;

	// 対象のローカル座標で指定した球を、複数点の遮蔽物判定で確認する
	bool IsVisible(const Object& target, const Vector3& centerOffset, float radius) const;

	// 視点取得
	const Vector3& GetEye() const
	{
		SyncTransform();
		return eye;
	}

	// 注視点取得
	const Vector3& GetFocus() const
	{
		SyncTransform();
		return focus;
	}

	// 上方向取得
	const Vector3& GetUp() const
	{
		SyncTransform();
		return up;
	}

	// 前方向取得
	const Vector3& GetFront() const
	{
		SyncTransform();
		return front;
	}

	// 右方向取得
	const Vector3& GetRight() const
	{
		SyncTransform();
		return right;
	}

	GETTER(priority)
	void SetPriority(int value)
	{
		priority = value;
		priorityChanged = true;
	}

private:
	void SyncTransform() const;
	void UpdateAxes(const Matrix& world) const;
	mutable Vector3 transformPosition;
	mutable Quaternion transformRotation;
	bool viewConfigured = false;
	float focusDistance = 5.0f;
	mutable Matrix view;
	Matrix projection;
	float verticalFov = DirectX::XM_PIDIV4;
	float fovOverride = 0.0f;
	float aspectRatio = 1280.0f / 720.0f;
	float nearClip = 0.1f;
	float farClip = 1000.0f;

	mutable Vector3 eye;
	mutable Vector3 focus;

	mutable Vector3 up;
	mutable Vector3 front;
	mutable Vector3 right;

	int priority = 0;
	bool priorityChanged = false;
	int normalizedPriority = 0;
	GETTER(normalizedPriority)
	bool HasPriorityChange() const
	{
		return priorityChanged;
	}
	void SetNormalizedPriority(int value)
	{
		priority = value;
		normalizedPriority = value;
		priorityChanged = false;
	}

	// インスペクタ
	ImGui::bynder_view<float> fovView{this, "Field of View", [this] { return GetVerticalFovDegrees(); },
		[this](float value) { SetVerticalFovDegrees(value); }, true, ImGui::FlagType::degrees, {.speed = 0.1f, .min = 10.0f, .max = 120.0f}};
	ImGui::bynder_view<int> priorityView{this, "Priority", [this] { return priority; },
		[this](int value) { SetPriority(value); }, true, ImGui::FlagType::standard};

	friend class Stage;
};
