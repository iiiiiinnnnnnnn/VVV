#ifndef FOG_DATA
#define FOG_DATA

#include "../../Source/Rendering/Shader/CommonBufferSlots.h"

struct FogData
{
    float4 distanceFogColor;
    
    float distanceFogStart;
    float distanceFogEnd;
    float distanceFogStrength;
    float distanceFogEnabled;

    float DistanceFogFactor(float3 worldPosition, float3 viewPosition)
    {
        float distanceFromCamera = distance(viewPosition, worldPosition);
        float fogEnd = max(distanceFogEnd, distanceFogStart + 0.001f);
        float fog = smoothstep(distanceFogStart, fogEnd, distanceFromCamera);
        float enabled = step(0.5f, distanceFogEnabled);
        return fog * fog * saturate(distanceFogStrength) * enabled;
    }

    float3 DistanceFogColor()
    {
        return distanceFogColor.rgb;
    }

    float3 ApplyDistanceFog(float3 color, float3 worldPosition, float3 viewPosition)
    {
        return lerp(color, DistanceFogColor(), DistanceFogFactor(worldPosition, viewPosition));
    }
};

cbuffer Fog : register(COMMON_BUFFER_REGISTER(COMMON_FOG_SLOT))
{
    FogData fogData;
};

#endif