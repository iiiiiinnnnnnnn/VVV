#ifndef DISSOLVE_HLSLI
#define DISSOLVE_HLSLI

float DissolveNoise(float2 uv)
{
    const float2 hashDirection = float2(127.1f, 311.7f);
    const float hashScale = 43758.5453f;
    
    const float2 scaledUV = uv * 32.0f;
    float2 cell = floor(scaledUV);
    float2 blend = frac(scaledUV);
    blend = blend * blend * (3.0f - 2.0f * blend);
    float4 samples = frac(sin(float4(
        dot(cell, hashDirection),
        dot(cell + float2(1, 0), hashDirection),
        dot(cell + float2(0, 1), hashDirection),
        dot(cell + float2(1, 1), hashDirection))) * hashScale);
    
    return lerp(lerp(samples.x, samples.y, blend.x), lerp(samples.z, samples.w, blend.x), blend.y);
}

void ApplyDissolve(float2 uv, float amount)
{
    if (amount > 0.0f) clip(DissolveNoise(uv) - amount);
}

float DissolveAlpha(float noise, float amount, float softness)
{
    if (amount >= 1.0f) return 0.0f;
    if (amount <= 0.0f) return 1.0f;
    if (softness > 0.0f)
    {
        float threshold = lerp(-softness, 1.0f + softness, amount);
        return smoothstep(threshold - softness, threshold + softness, noise);
    }
    return step(amount, noise);
}

#endif
