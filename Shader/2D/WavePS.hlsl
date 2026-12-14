#include "BaseSprite.hlsli"
#include "../CBuffers/TimeData.hlsli"

Texture2D spriteTexture : register(t0);
SamplerState spriteSampler : register(s0);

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
    float4 result = spriteTexture.Sample(spriteSampler, pin.texcoord);
    if (decodeSrgb > 0.5f) result = DecodeSpriteColor(result);
    result *= color;

    float wave = 0.5f + 0.5f * cos(pin.position.x * frequency - unscaledTime * waveSpeed);
    result.a *= pin.alpha * lerp(minAlpha, 1.0f, wave);
    return result;
}
