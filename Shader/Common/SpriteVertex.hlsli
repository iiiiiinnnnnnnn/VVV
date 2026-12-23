#ifndef SPRITE_VERTEX_HLSLI
#define SPRITE_VERTEX_HLSLI

struct VS_OUT
{
	float4 position : SV_POSITION;
	float2 texcoord : TEXCOORD;
	float alpha : COLOR0;
};

#endif
