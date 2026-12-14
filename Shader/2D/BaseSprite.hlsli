#ifndef BASE_SPRITE
#define BASE_SPRITE

// 頂点シェーダー出力データ
struct VS_OUT
{
	float4 position : SV_POSITION;
	float2 texcoord : TEXCOORD;
	float alpha : COLOR0;
};

float4 DecodeSpriteColor(float4 value)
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
