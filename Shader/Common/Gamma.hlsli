#ifndef SHADER_GAMMA_HLSLI
#define SHADER_GAMMA_HLSLI

static const float GammaFactor = 2.2f;

float4 SrgbToLinear(float4 value)
{
    float3 low = value.rgb / 12.92f;
    float3 high = pow(max((value.rgb + 0.055f) / 1.055f, 0.0f), 2.4f);
    value.rgb = float3(
        value.r <= 0.04045f ? low.r : high.r,
        value.g <= 0.04045f ? low.g : high.g,
        value.b <= 0.04045f ? low.b : high.b);
    return value;
}

#endif
