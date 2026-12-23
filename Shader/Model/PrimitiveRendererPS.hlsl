#ifndef SHADER_MODEL_PRIMITIVERENDERERPS_HLSL
#define SHADER_MODEL_PRIMITIVERENDERERPS_HLSL

#include "Common/PrimitiveRenderer.hlsli"

float4 main(VS_OUT pin) : SV_TARGET
{
	return pin.color;
}

#endif
