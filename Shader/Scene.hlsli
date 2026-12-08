#ifndef __SCENE_HLSLI__
#define __SCENE_HLSLI__

#include "LightData.hlsli"
#include "FogData.hlsli"
#include "TimeData.hlsli"

cbuffer CbScene : register(b7)
{
    row_major float4x4 viewProjection;
    float3 viewPosition;
    float previewShadingMode;
    LightData lightData;
    FogData fogData;
    TimeData timeData;
};

#endif