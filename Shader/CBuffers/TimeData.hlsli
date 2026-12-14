#ifndef TIME_DATA
#define TIME_DATA

#include "../../Source/Rendering/Shader/CommonBufferSlots.h"

cbuffer Time : register(COMMON_BUFFER_REGISTER(COMMON_TIME_SLOT))
{
    float scale;
    float time;
    float unscaledTime;
    float deltaTime;
    
    float unscaledDeltaTime;
    uint paused;
    float2 _timePadding;
};

#endif
