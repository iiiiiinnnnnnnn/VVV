#pragma once

#include <array>

struct ShadowData
{
	static constexpr int CascadeCount = 4;
	std::array<Matrix, CascadeCount> lightViewProjections{};
	
	Vector4 cascadeSplits = {};
	
	Vector4 cameraFront = {};
	
	Color shadowColor = {0.2f, 0.2f, 0.2f, 1.0f};

	float shadowBias = 0.001f;
	int pcfKernelSize = 2;
	Vector2 padding = {};
};
