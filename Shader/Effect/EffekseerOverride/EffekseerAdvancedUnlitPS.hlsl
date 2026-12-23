#ifndef SHADER_EFFECT_EFFEKSEEROVERRIDE_EFFEKSEERADVANCEDUNLITPS_HLSL
#define SHADER_EFFECT_EFFEKSEEROVERRIDE_EFFEKSEERADVANCEDUNLITPS_HLSL

#define main EffekseerMain
#include "Original/ad_model_unlit_ps.fx"
#undef main
#include "EffekseerFog.hlsli"

float4 main(const PS_Input input) : SV_TARGET
{
	return ApplyEffectFog(EffekseerMain(input), input.PosVS);
}

#endif
