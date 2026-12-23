#ifndef SHADER_MODEL_PRIMITIVERENDERERVS_HLSL
#define SHADER_MODEL_PRIMITIVERENDERERVS_HLSL

#include "Common/PrimitiveRenderer.hlsli"

VS_OUT main(VS_IN vin)
{
	VS_OUT vout;
	vout.position = mul(vin.position, viewProjection);
	vout.color = vin.color;

	return vout;
}

#endif
