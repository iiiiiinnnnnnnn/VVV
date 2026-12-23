#ifndef SHADER_SCREEN_GAUSSIANFILTERINGPS_HLSL
#define SHADER_SCREEN_GAUSSIANFILTERINGPS_HLSL

#include "../Common/Samplers.hlsli"
#include "Common/Screen.hlsli"

//  カーネル最大サイズ
static const int KernelMax = 25;

Texture2D texture0 : register(t0);

cbuffer GAUSSIAN_FILTER : register(b1)
{
    float4 weights[KernelMax * KernelMax];
    
    float kernel_size;
    float2 texcel;
    float decodeSrgb;
};

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 color = (float4) 0;
    color.a = 1;
    
    //  指定のカーネルサイズ分周囲から色を取得。CPU側で計算した重みを積和していく
    for (int i = 0; i < kernel_size * kernel_size; i++)
    {
        float2 offset = texcel * weights[i].xy;
        float weight = weights[i].z;
        float4 sampleColor = texture0.Sample(materialSampler0, pin.texcoord + offset);
        if (decodeSrgb > 0.5f) sampleColor = SrgbToLinear(sampleColor);
        color.rgb += sampleColor.rgb * weight;
    }
    
    color.a *= pin.alpha;
    return color;
}

#endif
