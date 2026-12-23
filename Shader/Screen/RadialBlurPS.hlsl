#ifndef SHADER_SCREEN_RADIALBLURPS_HLSL
#define SHADER_SCREEN_RADIALBLURPS_HLSL

#include "../Common/Samplers.hlsli"
#include "Common/Screen.hlsli"

cbuffer CbRadialBlur : register(b1)
{
    float radius;
    int samplingCount;
    float2 center;
    
    float maskRadius;
    float3 DUMMY;
};

Texture2D sceneMap : register(t0);

float4 main(VS_OUT pin) : SV_TARGET
{
    float2 sceneMapSize;
    sceneMap.GetDimensions(sceneMapSize.x, sceneMapSize.y);

    float4 color = sceneMap.Sample(linearClamp, pin.texcoord);
    float4 resultColor = color;

    float2 blurVector = (center - pin.texcoord);
    blurVector *= (radius / sceneMapSize.xy) / samplingCount;
    for (int index = 1; index < samplingCount; ++index)
    {
        resultColor += sceneMap.Sample(linearClamp, pin.texcoord + blurVector * index);
    }

    //  指定の範囲内は適応量を変える
    float maskValue = saturate(
    (length(pin.texcoord - center)) /
    (maskRadius / min(sceneMapSize.x, sceneMapSize.y)));
    
    return lerp(color, resultColor / samplingCount, maskValue);
}

#endif
