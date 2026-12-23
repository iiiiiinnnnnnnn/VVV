#ifndef SHADER_MODEL_COMMON_TERRAINGRASS_HLSLI
#define SHADER_MODEL_COMMON_TERRAINGRASS_HLSLI

#include "../../Common/Samplers.hlsli"
#include "../../Common/LightData.hlsli"
#include "../../Common/FogData.hlsli"
#include "../../Common/TimeData.hlsli"

cbuffer TerrainGrassConstants : register(b0)
{
    row_major float4x4 world;
    
    row_major float4x4 viewProjection;
    
    float3 cameraPosition;
    float grassPadding;
    
    float width;
    float height;
    float windStrength;
    float windSpeed;
    
    float sizeVariation;
    float drawDistance;
    float terrainSize;
    float shadingMode;
    
    float4 tint;
};

Texture2D<float4> terrainDataMap : register(t0);

struct VS_IN
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float random : TEXCOORD0;
};

struct GS_IN
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float random : TEXCOORD0;
};

struct PS_IN
{
    float4 position : SV_POSITION;
    float3 worldPosition : TEXCOORD0;
    float shade : TEXCOORD1;
    float3 normal : TEXCOORD2;
};

#endif
