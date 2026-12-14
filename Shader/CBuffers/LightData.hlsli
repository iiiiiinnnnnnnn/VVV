#ifndef LIGHT_DATA
#define LIGHT_DATA

#include "../../Source/Rendering/Shader/CommonBufferSlots.h"

struct DirectionalLight
{
    float3 direction;
    float _dummyCbDirectionalLight;
    
    float4 color;
};

struct PointLight
{
    float3 position;
    float range;
    
    float4 color;
};

struct SpotLight
{
    float3 position;
    float _dummyCbSpotLight1;
    
    float3 direction;
    float _dummyCbSpotLight2;
    
    float4 color;
    
    float range;
    float innerConeAngle;
    float outerConeAngle;
    float _dummyCbSpotLight3;
};

struct AreaLight
{
    float3 position;
    float width;
    
    float3 direction; // 法線
    float height;
    
    float3 right; // 矩形X軸
    float range;
    
    float4 color;
};

#define MaxLights 150
#define MaxDirectionalLights MaxLights
#define MaxPointLights MaxLights
#define MaxSpotLights MaxLights
#define MaxAreaLights MaxLights
struct LightData
{
    DirectionalLight directionalLights[MaxDirectionalLights];
    PointLight pointLights[MaxPointLights];
    SpotLight spotLights[MaxSpotLights];
    AreaLight areaLights[MaxAreaLights];
    float4 ambientColor;
    int pointLightCount;
    int spotLightCount;
    int areaLightCount;
    int directionalLightCount;
};

// 光源へ向かう方向と、色・強度・減衰を適用した入射光を求める。
struct LightSample
{
    float3 direction;
    float3 color;
};

LightSample SampleDirectionalLight(DirectionalLight light, float3 worldPosition)
{
    LightSample result;
    result.direction = normalize(-light.direction);
    result.color = light.color.rgb * light.color.a;
    return result;
}

LightSample SamplePointLight(PointLight light, float3 worldPosition)
{
    LightSample result = (LightSample)0;
    float3 toLight = light.position - worldPosition;
    float distanceToLight = length(toLight);
    if (distanceToLight >= light.range) return result;

    result.direction = toLight / max(distanceToLight, 0.0001f);
    float attenuation = 1.0f - distanceToLight / light.range;
    result.color = light.color.rgb * light.color.a * attenuation * attenuation;
    return result;
}

LightSample SampleSpotLight(SpotLight light, float3 worldPosition)
{
    LightSample result = (LightSample)0;
    float3 toLight = light.position - worldPosition;
    float distanceToLight = length(toLight);
    if (distanceToLight >= light.range) return result;

    result.direction = toLight / max(distanceToLight, 0.0001f);
    float attenuation = 1.0f - distanceToLight / light.range;
    attenuation *= attenuation;
    float angle = dot(normalize(light.direction), -result.direction);
    float coneWidth = max(light.innerConeAngle - light.outerConeAngle, 0.0001f);
    attenuation *= saturate(1.0f - (light.innerConeAngle - angle) / coneWidth);
    result.color = light.color.rgb * light.color.a * attenuation;
    return result;
}

LightSample SampleAreaLight(AreaLight light, float3 worldPosition)
{
    LightSample result = (LightSample)0;
    float3 up = normalize(light.direction);
    float3 right = normalize(light.right);
    float3 toSurface = worldPosition - light.position;
    float2 projection = float2(dot(toSurface, right), dot(toSurface, up));
    float2 halfSize = float2(light.width, light.height) * 0.5f;
    float2 clampedProjection = clamp(projection, -halfSize, halfSize);
    float3 nearest = light.position + right * clampedProjection.x + up * clampedProjection.y;
    float3 toLight = nearest - worldPosition;
    float distanceToLight = length(toLight);
    if (distanceToLight >= light.range) return result;

    result.direction = toLight / max(distanceToLight, 0.0001f);
    float attenuation = 1.0f - distanceToLight / light.range;
    attenuation *= attenuation;
    float3 surfaceDirection = -toSurface / max(length(toSurface), 0.0001f);
    attenuation *= saturate(dot(surfaceDirection, up));
    result.color = light.color.rgb * light.color.a * attenuation;
    return result;
}

float3 GetAmbientLighting(LightData lights)
{
    return lights.ambientColor.rgb * lights.ambientColor.a;
}

// 草などの拡散光用。PBRでは各ライトのサンプル結果にBRDFを適用する
float3 CalculateDiffuseLighting(LightData lights, float3 worldPosition, float3 normal)
{
    float3 lighting = GetAmbientLighting(lights);
    for (int i = 0; i < lights.directionalLightCount && i < MaxDirectionalLights; ++i)
    {
        LightSample light = SampleDirectionalLight(lights.directionalLights[i], worldPosition);
        lighting += light.color * saturate(dot(normal, light.direction));
    }

    for (int i = 0; i < lights.pointLightCount && i < MaxPointLights; ++i)
    {
        LightSample light = SamplePointLight(lights.pointLights[i], worldPosition);
        lighting += light.color * saturate(dot(normal, light.direction));
    }

    for (int i = 0; i < lights.spotLightCount && i < MaxSpotLights; ++i)
    {
        LightSample light = SampleSpotLight(lights.spotLights[i], worldPosition);
        lighting += light.color * saturate(dot(normal, light.direction));
    }

    for (int i = 0; i < lights.areaLightCount && i < MaxAreaLights; ++i)
    {
        LightSample light = SampleAreaLight(lights.areaLights[i], worldPosition);
        lighting += light.color * saturate(dot(normal, light.direction));
    }

    return lighting;
}

cbuffer Light : register(COMMON_BUFFER_REGISTER(COMMON_LIGHT_SLOT))
{
    LightData lightData;
};

#endif