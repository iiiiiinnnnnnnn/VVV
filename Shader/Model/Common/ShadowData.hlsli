#ifndef SHADOW_DATA_HLSLI
#define SHADOW_DATA_HLSLI

#include "CommonBufferSlots.h"

static const int ShadowCascadeCount = 4;

cbuffer ShadowData : register(COMMON_BUFFER_REGISTER(COMMON_SHADOW_SLOT))
{
    row_major float4x4 light_view_projections[ShadowCascadeCount];
    float4 cascade_splits;
    float4 camera_front;
    float4 shadowColor; // 影の色
    float shadowBias; // 震度バイアス
    int pcfKernelSize; // PCFカーネルサイズ
    float2 _dummyShadowData;
};

#endif
