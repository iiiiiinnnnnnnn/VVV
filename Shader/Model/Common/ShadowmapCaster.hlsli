#ifndef SHADER_MODEL_COMMON_SHADOWMAPCASTER_HLSLI
#define SHADER_MODEL_COMMON_SHADOWMAPCASTER_HLSLI

#include "SkinningData.hlsli"

cbuffer CbShadowScene : register(b7)
{
    row_major float4x4 lightViewProjection;
};

#endif
