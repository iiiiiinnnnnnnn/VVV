#ifndef SHADER_SCREEN_DEPTHOFFIELD_HLSLI
#define SHADER_SCREEN_DEPTHOFFIELD_HLSLI

#include "Common/Screen.hlsli"

cbuffer CbDepthOfField : register(b1)
{
    row_major float4x4 inverseProjection;
    
    float focusDistance;
    float focusRange;
    float nearStrength;
    float farStrength;
    
    float2 blurStep;
    float2 padding;
};

#endif
