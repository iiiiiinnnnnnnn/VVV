#ifndef MODEL_HLSLI
#define MODEL_HLSLI


struct VS_OUT
{
    float4 vertex       : SV_POSITION;
    float2 texcoord     : TEXCOORD0;
    float3 normal       : NORMAL;
    float3 position     : POSITION;
    float3 tangent      : TANGENT;
};

#endif
