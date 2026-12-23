#ifndef SHADER_WIDGET_BASEWIDGETVS_HLSL
#define SHADER_WIDGET_BASEWIDGETVS_HLSL

#include "Common/Widget.hlsli"

VS_OUT main(float4 position : POSITION, float2 texcoord : TEXCOORD, float alpha : COLOR0)
{
	VS_OUT vout;
	vout.position = position;
	vout.texcoord = texcoord;
	vout.alpha = alpha;
	return vout;
}

#endif
