#ifndef SHADER_MODEL_UNLITPS_HLSL
#define SHADER_MODEL_UNLITPS_HLSL

#include "../Common/Dissolve.hlsli"
#include "../Common/Samplers.hlsli"
#include "Common/PBR.hlsli"

Texture2D baseMap : register(t0);

float4 main(VS_OUT input) : SV_TARGET
{
    ApplyDissolve(input.texcoord, dissolveAmount);
    
    float4 textureColorSRGB = useBaseColorTexture != 0
        ? baseMap.Sample(materialSampler0, input.texcoord)
        : float4(1.0f, 1.0f, 1.0f, 1.0f);

    float4 textureColor = float4(
        pow(textureColorSRGB.rgb, GammaFactor),
        textureColorSRGB.a);

    float4 color = textureColor * baseColor;
    color.rgb += emissionColor.rgb * emissionColor.a;
    
    return color;
}

#endif
