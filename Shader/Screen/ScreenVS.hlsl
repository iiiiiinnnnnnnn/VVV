#ifndef SHADER_SCREEN_SCREENVS_HLSL
#define SHADER_SCREEN_SCREENVS_HLSL

#include "Common/Screen.hlsli"

VS_OUT main(float4 position : POSITION, float2 texcoord : TEXCOORD)
{
    VS_OUT vout;
    vout.position = position;
    vout.texcoord = texcoord;
    vout.alpha = 1.0f;
    return vout;
}

#endif
