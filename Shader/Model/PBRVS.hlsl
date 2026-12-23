#ifndef SHADER_MODEL_PBRVS_HLSL
#define SHADER_MODEL_PBRVS_HLSL

#include "../Common/CameraData.hlsli"
#include "Common/SkinningData.hlsli"
#include "Common/Model.hlsli"
#include "Common/Vibration.hlsli"

VS_OUT main(
    float4 position     : POSITION,
    float3 normal       : NORMAL,
    float4 tangent      : TANGENT,
    float2 texcoord     : TEXCOORD,
    float4 boneWeights  : BONE_WEIGHTS,
    uint4  boneIndices  : BONE_INDICES)
{
    VS_OUT vout = (VS_OUT)0;

    // スキニング（boneTransformsにワールド変換が含まれているのでworld行列は不要）
    float4 worldPos      = SkinningPosition(position, boneWeights, boneIndices);
    float3 worldNormal   = SkinningVector(normal, boneWeights, boneIndices);
    float3 worldTangent  = SkinningVector(tangent.xyz, boneWeights, boneIndices);

    worldPos.xyz += vivDir.xyz * vivPower;

    // クリップ空間
    vout.vertex   = mul(float4(worldPos.xyz, 1.0f), viewProjection);
    vout.position = worldPos.xyz; // ワールド座標をPSに渡す

    vout.normal   = normalize(worldNormal);
    vout.tangent  = normalize(worldTangent);
    vout.texcoord = texcoord;

    return vout;
}

#endif
