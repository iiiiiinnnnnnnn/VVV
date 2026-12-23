#ifndef SHADER_MODEL_SHAPERENDERERPS_HLSL
#define SHADER_MODEL_SHAPERENDERERPS_HLSL

#include "Common/ShapeRenderer.hlsli"

float4 main(VS_OUT pin) : SV_TARGET
{
	return pin.color;
}

#endif
