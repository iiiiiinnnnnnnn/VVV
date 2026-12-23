#ifndef SHADER_MODEL_TERRAINGRASSPS_HLSL
#define SHADER_MODEL_TERRAINGRASSPS_HLSL

#include "Common/TerrainGrass.hlsli"

float4 main(PS_IN input) : SV_TARGET
{
    float3 baseColor = shadingMode > 1.5f ? float3(0.72f, 0.72f, 0.75f) : tint.rgb;
    float3 color = baseColor * (shadingMode > 0.5f && shadingMode < 1.5f ? 1.0f : input.shade);

    // フラット表示以外でライトを適用する
    if (shadingMode < 0.5f || shadingMode > 1.5f)
    {
        color *= CalculateDiffuseLighting(lightData, input.worldPosition, normalize(input.normal));
    }

    // 距離フォグ
    if (fogData.distanceFogEnabled > 0.5f)
    {
        const float distanceToCamera = distance(input.worldPosition, cameraPosition);
        const float fogDistance = max(fogData.distanceFogEnd - fogData.distanceFogStart, 0.001f);
        const float distanceFromFogStart = distanceToCamera - fogData.distanceFogStart;
        const float fogRateBeforeStrength = saturate(distanceFromFogStart / fogDistance);
        const float fogRate = fogRateBeforeStrength * fogData.distanceFogStrength;
        color = lerp(color, fogData.distanceFogColor.rgb, fogRate);
    }
    return float4(color, 1.0f);
}

#endif
