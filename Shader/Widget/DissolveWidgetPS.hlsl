#ifndef SHADER_WIDGET_DISSOLVEWIDGETPS_HLSL
#define SHADER_WIDGET_DISSOLVEWIDGETPS_HLSL

#include "../Common/Dissolve.hlsli"
#include "../Common/Samplers.hlsli"
#include "Common/Widget.hlsli"

Texture2D widgetTexture : register(t0);
Texture2D maskTexture : register(t1);

cbuffer CbDissolve : register(b1)
{
    float4 color;
    
    float amount;
    float maskScale;
    float softness;
    float decodeSrgb;
    
    float useTextureAlpha;
    float3 padding;
};

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 result = widgetTexture.Sample(materialSampler0, pin.texcoord);
    
    if (decodeSrgb > 0.5f) result = SrgbToLinear(result);
    if (useTextureAlpha < 0.5f) result.a = 1.0f;
    
    result *= color;
    
    if (amount >= 1.0f) return 0.0f;
    if (amount > 0.0f)
    {
        float2 maskUV = (pin.texcoord - 0.5f) * maskScale + 0.5f;
        float noise = maskTexture.Sample(materialSampler0, maskUV).r;
        result.a *= DissolveAlpha(noise, amount, softness);
    }
    
    result.a *= pin.alpha;
    return result;
}

#endif
