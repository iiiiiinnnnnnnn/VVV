#ifndef SHADER_SCREEN_VIGNETTEPS_HLSL
#define SHADER_SCREEN_VIGNETTEPS_HLSL

#include "../Common/Samplers.hlsli"
#include "Common/Screen.hlsli"

cbuffer CbVignette : register(b1)
{
    float4 color;
    
    float2 center;
    float intensity;
    float smoothness;
    
    float rounded;
    float roundness;
    float2 DUMMY;

	float4 tintColor;
    
	float tintIntensity;
	float widgetMode;
	float decodeSrgb;
	float DUMMY2;
};

Texture2D sceneMap : register(t0);

float4 main(VS_OUT pin) : SV_TARGET
{
    float2 sceneMapSize;
    sceneMap.GetDimensions(sceneMapSize.x, sceneMapSize.y);

    float4 sceneColor = sceneMap.Sample(materialSampler0, pin.texcoord);
	if (widgetMode > 0.5f)
	{
		if (decodeSrgb > 0.5f) sceneColor = SrgbToLinear(sceneColor);
		sceneColor.a *= color.a * pin.alpha;
	}
    
	sceneColor.rgb = lerp(
		sceneColor.rgb,
		sceneColor.rgb * tintColor.rgb,
		saturate(tintIntensity));

    //  周辺減光処理
    float2 d = abs(pin.texcoord - center) * intensity;

    //  減光をスクリーンに合わすかどうか
    d.x *= lerp(1.0f, sceneMapSize.x / sceneMapSize.y, rounded);

    // 距離に応じてなだらかに濃くし、角で混合率が急に100%になるのを避ける
    d = pow(d, max(roundness, 0.001f));

    float vignetteFactor = exp(-dot(d, d) * max(smoothness, 0.0f));
    float vignetteAmount = 1.0f - vignetteFactor;

    sceneColor.rgb = lerp(sceneColor.rgb, color.rgb, vignetteAmount);

    return sceneColor;
}

#endif
