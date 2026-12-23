#ifndef SHADER_SCREEN_SSAOCOMPOSITEPS_HLSL
#define SHADER_SCREEN_SSAOCOMPOSITEPS_HLSL

#include "../Common/Samplers.hlsli"
#include "Common/Screen.hlsli"

Texture2D sceneMap : register(t0);
Texture2D ssaoMap : register(t1);


float4 main(VS_OUT pin) : SV_TARGET
{
    float4 color = sceneMap.Sample(linearClamp, pin.texcoord);
    float ao = ssaoMap.Sample(linearClamp, pin.texcoord).r;
    color.rgb *= ao;
    return color;
}

#endif
