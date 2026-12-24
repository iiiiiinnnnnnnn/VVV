#include "FreeCameraController.h"

#include "Application/Time/GameTime.h"

FreeCameraController::FreeCameraController(Object* owner) : CameraController(owner)
{
}

// 向きはそのままで対象に寄る
void FreeCameraController::FocusOn(const Vector3& target)
{
	Vector3 viewDirection = focus - eye;
	if (viewDirection.LengthSquared() < 0.000001f) viewDirection = Vector3::UnitZ;
	viewDirection.Normalize();
	focus = target;
	eye = focus - viewDirection * (std::max)(distance, 0.1f);
}

void FreeCameraController::SyncCameraToController(const Camera& camera)
{
	eye = camera.GetEye();
	focus = camera.GetFocus();
	up = camera.GetUp();
	right = camera.GetRight();
	distance = Vector3::Distance(eye, focus);

	// 前方向から角度を逆算(上下反転も考慮)
	const Vector3& front = camera.GetFront();
	angleX = ::asinf(-front.y);
	if (up.y < 0)
	{
		angleX = (front.y > 0 ? -DirectX::XM_PI : DirectX::XM_PI) - angleX;
		angleY = ::atan2f(front.x, front.z);
	}
	else
	{
		angleY = ::atan2f(-front.x, -front.z);
	}
}

void FreeCameraController::SyncControllerToCamera(Camera& camera)
{
	const float blend = Game::Time::unscaledDeltaTime * CameraFollowSpeed;
	camera.SetLookAt(Vector3::Lerp(camera.GetEye(), eye, blend), Vector3::Lerp(camera.GetFocus(), focus, blend),
		Vector3::Lerp(camera.GetUp(), up, blend));
}

void FreeCameraController::UpdateCamera()
{
	if (!InputKit::InputSystem::IsFocusedWindow(true)) return;

	const ImGuiIO& io = ImGui::GetIO();
	InputKit::Mouse& mouse = InputKit::InputSystem::Instance().GetMouse();

	const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
	const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
	const bool canClick = !io.WantCaptureMouse;
	const bool rightDrag = canClick && (mouse.GetButton() & InputKit::Mouse::BTN_RIGHT) != 0;
	const bool leftDrag = canClick && (mouse.GetButton() & InputKit::Mouse::BTN_LEFT) != 0;
	const bool middleDrag = canClick && (mouse.GetButton() & InputKit::Mouse::BTN_MIDDLE) != 0;
	const bool orbit = alt && leftDrag;

	// 回転
	if (orbit || rightDrag)
	{
		angleY += mouse.GetAxisX() * MouseRotationSensitivity;
		angleX += mouse.GetAxisY() * MouseRotationSensitivity;

		// ジンバルロック防止
		const float pitchLimit = DirectX::XM_PIDIV2 - 0.01f;
		angleX = std::clamp(angleX, -pitchLimit, pitchLimit);

		if (angleY > DirectX::XM_PI) angleY -= DirectX::XM_2PI;
		else if (angleY < -DirectX::XM_PI) angleY += DirectX::XM_2PI;
	}

	const float sx = ::sinf(angleX);
	const float cx = ::cosf(angleX);
	const float sy = ::sinf(angleY);
	const float cy = ::cosf(angleY);

	Vector3 frontAxis(-cx * sy, -sx, -cx * cy);
	frontAxis.Normalize();
	Vector3 rightAxis(cy, 0, -sy);
	rightAxis.Normalize();
	const Vector3 upAxis = rightAxis.Cross(frontAxis);

	if (rightDrag)
	{
		// 右ドラッグ中はWASDQEで移動
		Vector3 move = Vector3::Zero;
		if (GetAsyncKeyState('W') & 0x8000) move += frontAxis;
		if (GetAsyncKeyState('S') & 0x8000) move -= frontAxis;
		if (GetAsyncKeyState('A') & 0x8000) move += rightAxis;
		if (GetAsyncKeyState('D') & 0x8000) move -= rightAxis;
		if (GetAsyncKeyState('E') & 0x8000) move += upAxis;
		if (GetAsyncKeyState('Q') & 0x8000) move -= upAxis;

		if (move.LengthSquared() > 0.0f)
		{
			move.Normalize();
			eye += move * (shift ? moveSpeed * 3.0f : moveSpeed) * Game::Time::unscaledDeltaTime;
		}
		focus = eye + frontAxis * distance;
	}
	else if (orbit)
	{
		eye = focus - frontAxis * distance;
	}
	else
	{
		// ホイールでズーム(Ctrl中はFOV調整なので除外)
		if (canClick && !io.KeyCtrl && mouse.GetWheel() != 0)
			distance = (std::max)(distance - mouse.GetWheel() * distance * 0.1f, 0.1f);

		// 中ドラッグでパン
		if (middleDrag)
		{
			const float panSpeed = distance * 0.2f;
			const Vector3 pan = rightAxis * (mouse.GetAxisX() * 0.01f) * panSpeed +
								upAxis * (mouse.GetAxisY() * 0.01f) * panSpeed;
			eye += pan;
			focus += pan;
		}
		eye = focus - frontAxis * distance;
	}

	const Matrix world = DirectX::XMMatrixTranspose(Matrix::CreateLookAt(eye, focus, upAxis));
	right = Vector3::TransformNormal(Vector3(1, 0, 0), world);
	up = Vector3::TransformNormal(Vector3(0, 1, 0), world);
}

void FreeCameraController::OnFocusLost()
{
	InputKit::Mouse& mouse = InputKit::InputSystem::Instance().GetMouse();
	mouse.SetCursorLock(false);
	mouse.SetCursorVisible(true);

	ImGui::GetIO().ClearEventsQueue();
}
