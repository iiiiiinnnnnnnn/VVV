#ifndef SHADER_MODEL_COMMON_SHAPERENDERER_HLSLI
#define SHADER_MODEL_COMMON_SHAPERENDERER_HLSLI

struct VS_OUT
{
	float4 position : SV_POSITION;
	float4 color    : COLOR;
};

cbuffer CbMesh : register(b0)
{
	row_major float4x4	worldViewProjection;
	
	float4				color;
};

#endif
