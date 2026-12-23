#ifndef SAMPLERS_HLSLI
#define SAMPLERS_HLSLI

// 共通サンプラー
SamplerState linearWrap : register(s0);
SamplerState linearClamp : register(s1);
SamplerState pointWrap : register(s2);
SamplerState pointClamp : register(s3);
SamplerState anisotropicWrap : register(s4);

// マテリアル用
SamplerState materialSampler0 : register(s5);
SamplerState materialSampler1 : register(s6);
SamplerState materialSampler2 : register(s7);
SamplerState materialSampler3 : register(s8);
SamplerState materialSampler4 : register(s9);
SamplerState materialSampler5 : register(s10);
SamplerState materialSampler6 : register(s11);
SamplerState materialSampler7 : register(s12);
SamplerState materialSampler8 : register(s13);
SamplerState materialSampler9 : register(s14);
SamplerState materialSampler10 : register(s15);

#endif
