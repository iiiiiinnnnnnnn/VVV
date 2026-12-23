#ifndef SHADER_WIDGET_WAVEPS_HLSL
#define SHADER_WIDGET_WAVEPS_HLSL

#include "../Common/Samplers.hlsli"
#include "../Common/TimeData.hlsli"
#include "Common/Widget.hlsli"

Texture2D widgetTexture : register(t0);

cbuffer Wave : register(b0)
{
    float4 color;
    
    float waveSpeed;
    float frequency;
    float minAlpha;
    float decodeSrgb;
};

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 result = widgetTexture.Sample(materialSampler0, pin.texcoord);
    if (decodeSrgb > 0.5f) result = SrgbToLinear(result);
    result *= color;

    float wave = 0.5f + 0.5f * cos(pin.position.x * frequency - unscaledTime * waveSpeed);
    result.a *= pin.alpha * lerp(minAlpha, 1.0f, wave);
    return result;
}

#endif
