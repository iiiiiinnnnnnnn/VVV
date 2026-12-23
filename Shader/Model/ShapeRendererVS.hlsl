#ifndef SHADER_MODEL_SHAPERENDERERVS_HLSL
#define SHADER_MODEL_SHAPERENDERERVS_HLSL

#include "Common/ShapeRenderer.hlsli"

VS_OUT main(float4 position : POSITION)
{
	VS_OUT vout;
	vout.position = mul(position, worldViewProjection);
	vout.color = color;

	return vout;
}

#endif
