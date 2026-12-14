// ShadowmapCaster.hlsli

#include "../CBuffers/SkinningData.hlsli"

cbuffer CbShadowScene : register(b7)
{
    row_major float4x4 lightViewProjection;
};
