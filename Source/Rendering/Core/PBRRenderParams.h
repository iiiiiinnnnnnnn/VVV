#pragma once

#include "Rendering/Core/MaterialMap.h"

struct PBRRenderParams
{
	// マテリアル名ごとの上書き。マテリアルは共有なので別に持つ
	std::unordered_map<std::string, MaterialMap> materials;
	float dissolveAmount = 0.0f;
	Vector3 vibrationDirection = Vector3::Zero;
	float vibrationPower = 0.0f;
	Color baseColorTint = Color(1, 1, 1, 1);
	bool unlit = false;
	bool justDodgeUnlit = false;
	Vector4 justDodgeFade = {0.0f, 0.30f, 0.03f, 0.22f};
};
