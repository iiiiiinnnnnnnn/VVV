#ifndef SCREEN_HLSLI
#define SCREEN_HLSLI

#include "../../Common/Gamma.hlsli"

struct VS_OUT
{
	float4 position : SV_POSITION;
	float2 texcoord : TEXCOORD;
	float alpha : COLOR0;
};


#endif
