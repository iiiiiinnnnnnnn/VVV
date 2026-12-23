#pragma once

struct CameraData
{
	Matrix viewProjection = Matrix::Identity;

	Vector3 viewPosition = Vector3::Zero;
	float previewShadingMode = 0.0f;
};
