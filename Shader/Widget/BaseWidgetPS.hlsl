#ifndef SHADER_WIDGET_BASEWIDGETPS_HLSL
#define SHADER_WIDGET_BASEWIDGETPS_HLSL

#include "../Common/Samplers.hlsli"
#include "Common/Widget.hlsli"

Texture2D widgetTexture : register(t0);

cbuffer CbBase : register(b1)
{
    float4 color;
    
    float decodeSrgb;
    float3 padding;
};

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 final = widgetTexture.Sample(materialSampler0, pin.texcoord);
    
    if (decodeSrgb > 0.5f) final = SrgbToLinear(final);
    
    final *= color;
    final.a *= pin.alpha;
    
    return final;
}

#endif
