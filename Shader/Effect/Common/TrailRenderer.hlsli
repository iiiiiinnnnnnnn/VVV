#ifndef SHADER_EFFECT_COMMON_TRAILRENDERER_HLSLI
#define SHADER_EFFECT_COMMON_TRAILRENDERER_HLSLI

// TrailRenderer.hlsli

struct VS_IN
{
    float4 position : POSITION;
    float2 uv : TEXCOORD;
};

struct VS_OUT
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
};

cbuffer CbTrail : register(b0)
{
    row_major float4x4 viewProjection;
    float4 color;
    float4 endColor;
};

#endif
