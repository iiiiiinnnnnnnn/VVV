#ifndef SHADER_EFFECT_EFFEKSEEROVERRIDE_EFFEKSEERDISTORTIONPS_HLSL
#define SHADER_EFFECT_EFFEKSEEROVERRIDE_EFFEKSEERDISTORTIONPS_HLSL

#define main EffekseerMain
#include "Original/model_distortion_ps.fx"
#undef main
#include "EffekseerFog.hlsli"

float4 main(const PS_Input input) : SV_TARGET
{
	return ApplyEffectFog(EffekseerMain(input), input.PosVS);
}

#endif
