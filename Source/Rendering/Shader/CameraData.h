#pragma once

#include <Dx11Kit/Dx11Kit.h>

struct CameraData
{
	Matrix viewProjection = Matrix::Identity;
	Vector3 viewPosition = Vector3::Zero;
	float previewShadingMode = 0.0f;
};
