#ifndef __PBR_HLSLI__
#define __PBR_HLSLI__

#include "Model.hlsli"
#include "../../Common/Math.hlsli"
#include "../../Common/Gamma.hlsli"

cbuffer CbMaterial : register(b1)
{
    float4 baseColor;
    float4 emissiveColor;
    float4 emissionColor;
    float4 fresnelColor;

    float metalness;
    float roughness;
    float occlusion;
    float occlusionStrength;

    float shadowStrength;
    float fresnelPower;
    float fresnelStrength;
    int useMetalnessTexture;

    int useRoughnessTexture;
    int useOcclusionTexture;
    int useEmissiveTexture;
    int isFlatShading;

    int useBaseColorTexture;
    float dissolveAmount;
    float2 _dummyCbMaterial;
    
    float transmission;
    float indexOfRefraction;
    float refractionDistance;
    float _dummyTransmission;
};

#endif // __PBR_HLSLI__
