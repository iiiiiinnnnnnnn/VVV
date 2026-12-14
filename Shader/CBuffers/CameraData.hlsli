#ifndef CAMERA_DATA
#define CAMERA_DATA

#include "../../Source/Rendering/Shader/CommonBufferSlots.h"

cbuffer Camera : register(COMMON_BUFFER_REGISTER(COMMON_CAMERA_SLOT))
{
    row_major float4x4 viewProjection;
    float3 viewPosition;
    float previewShadingMode;
};

#endif
