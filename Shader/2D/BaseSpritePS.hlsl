#include "BaseSprite.hlsli"

Texture2D spriteTexture : register(t0);
SamplerState spriteSampler : register(s0);

cbuffer CbBase : register(b1)
{
    float4 color;
    float decodeSrgb;
    float3 padding;
};

float4 main(VS_OUT pin) : SV_TARGET
{
    float4 final = spriteTexture.Sample(spriteSampler, pin.texcoord);
    if (decodeSrgb > 0.5f) final = DecodeSpriteColor(final);
    final *= color;
    final.a *= pin.alpha;
    return final;
}
