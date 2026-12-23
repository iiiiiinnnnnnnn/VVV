#ifndef SHADER_MODEL_PBRPS_HLSL
#define SHADER_MODEL_PBRPS_HLSL

#include "../Common/CameraData.hlsli"
#include "../Common/FogData.hlsli"
#include "../Common/Dissolve.hlsli"
#include "../Common/Samplers.hlsli"
#include "Common/ShadowData.hlsli"
#include "Common/PBR.hlsli"
#include "Common/PBRFunctions.hlsli"
#include "Common/ShadowmapFunctions.hlsli"

// マテリアルテクスチャ
Texture2D baseMap : register(t0); // アルベド (sRGB)
Texture2D normalMap : register(t1); // 法線マップ
Texture2D occlusionMap : register(t3); // AO
Texture2D emissiveMap : register(t4); // エミッシブ (sRGB)
Texture2D transmissionBackground : register(t5);
Texture2D metalnessMap : register(t2);
Texture2D roughnessMap : register(t6);

// シャドウマップ
Texture2D shadowMaps[ShadowCascadeCount] : register(t8);

// IBL
Texture2D lut_ggx : register(t17); // GGXルックアップテーブル
TextureCube specular_pmrem : register(t18); // 事前計算鏡面反射
TextureCube diffuse_iem : register(t19); // 事前計算拡散反射

float3 SamplePbrShadowCascade(int cascadeIndex, float3 worldPosition)
{
    float3 coord = float3(0.0f, 0.0f, 0.0f);
    switch (cascadeIndex)
    {
        case 0:
            coord = CalcShadowTexcoord(worldPosition, light_view_projections[0]);
            break;
        case 1:
            coord = CalcShadowTexcoord(worldPosition, light_view_projections[1]);
            break;
        case 2:
            coord = CalcShadowTexcoord(worldPosition, light_view_projections[2]);
            break;
        default:
            coord = CalcShadowTexcoord(worldPosition, light_view_projections[3]);
            break;
    }
    
    if (!IsShadowTexcoordValid(coord))
        return 1.0f.xxx;
    
    float3 result = 1.0f.xxx;
    switch (cascadeIndex)
    {
        case 0:
            result = CalcShadowColorPCFFilter(shadowMaps[0], linearClamp, coord,
        shadowColor.rgb, shadowBias, pcfKernelSize);
            break;
        case 1:
            result = CalcShadowColorPCFFilter(shadowMaps[1], linearClamp, coord,
        shadowColor.rgb, shadowBias, pcfKernelSize);
            break;
        case 2:
            result = CalcShadowColorPCFFilter(shadowMaps[2], linearClamp, coord,
        shadowColor.rgb, shadowBias, pcfKernelSize);
            break;
        default:
            result = CalcShadowColorPCFFilter(shadowMaps[3], linearClamp, coord,
        shadowColor.rgb, shadowBias, pcfKernelSize);
            break;
    }
    
    return result;
}

float4 main(VS_OUT pin) : SV_TARGET
{
    ApplyDissolve(pin.texcoord, dissolveAmount);
    
    // -------------------------------------------------------------------------
    // テクスチャサンプリング
    // albedo と emissive は sRGB テクスチャ → PBR計算はリニア空間で行うため変換
    // metalness/roughness/AO はリニアデータなのでそのまま使う
    // -------------------------------------------------------------------------
    float4 albedoSRGB = useBaseColorTexture != 0
        ? baseMap.Sample(materialSampler0, pin.texcoord)
        : float4(1.0, 1.0, 1.0, 1.0);

    float4 albedo =
    float4(
        pow(albedoSRGB.rgb, GammaFactor),
        albedoSRGB.a)
    * baseColor;

    const float waterDepth = max(-0.5f - pin.position.y, 0.0f);
    // Y=-2.0では元の光を約0.5～1%まで減衰させる
    const float3 waterTransmittance = exp(-float3(3.5f, 3.2f, 3.0f) * waterDepth);
    const float3 deepWaterColor = float3(0.012f, 0.065f, 0.11f);

    float3 emissive;
    if (useEmissiveTexture != 0)
    {
        float3 emissiveSRGB =
        emissiveMap.Sample(materialSampler0, pin.texcoord).rgb;
        float3 emissiveMask = pow(emissiveSRGB, GammaFactor);
        float emissiveStrength = max(emissiveMask.r, max(emissiveMask.g, emissiveMask.b));
        emissive = emissiveColor.rgb * emissiveColor.a * emissiveStrength;
    }
    else
    {
        emissive = emissiveColor.rgb * emissiveColor.a;
    }
    emissive += emissionColor.rgb * emissionColor.a;

    float finalMetalness = clamp(metalness, 0.0f, 1.0f);
    float finalRoughness = clamp(roughness, 0.0001f, 1.0f);

    if (useRoughnessTexture != 0)
    {
        float value = roughnessMap.Sample(materialSampler0, pin.texcoord).r;
        finalRoughness = clamp(value, 0.0001f, 1.0f);
    }
    if (useMetalnessTexture != 0)
    {
        float value = metalnessMap.Sample(materialSampler0, pin.texcoord).r;
        finalMetalness = saturate(value);
    }

    float finalAO = clamp(occlusion, 0.0f, 1.0f);

	if (useOcclusionTexture != 0)
	{
		finalAO = occlusionMap.Sample(materialSampler0, pin.texcoord).r * occlusion;
	}

    finalAO = lerp(1.0f, finalAO, occlusionStrength);

    // PBRパラメーター
    float3 diffuse_reflectance = lerp(albedo.rgb, 0.0f, finalMetalness);
    float3 F0 = lerp(0.04f, albedo.rgb, finalMetalness);
    if (transmission > 0.0f)
    {
        float dielectricF0 = (indexOfRefraction - 1.0f) / (indexOfRefraction + 1.0f);
        F0 = (dielectricF0 * dielectricF0).xxx;
    }

    float3 N = normalize(pin.normal);
    float3 V = normalize(viewPosition - pin.position);

    float fresnel = pow(saturate(1.0f - dot(N, V)), max(fresnelPower, 0.0001f));
    float3 rimEmission = fresnelColor.rgb * fresnelColor.a * fresnel * fresnelStrength;

    float3 totalDiffuse, totalSpecular;
    CalculatePbrLighting(lightData, pin.position, N, V,
        diffuse_reflectance, F0, finalRoughness, totalDiffuse, totalSpecular);

    float3 shadow = 1.0f.xxx;
    float cameraDistance = dot(pin.position - viewPosition, camera_front.xyz);
    int cascadeIndex = SelectShadowCascade(cameraDistance, cascade_splits);
    if (cascadeIndex >= 0)
    {
        shadow = SamplePbrShadowCascade(cascadeIndex, pin.position);
        if (cascadeIndex < 3)
        {
            float blend = CalcShadowCascadeBlend(cameraDistance, cascadeIndex, cascade_splits);
            shadow = lerp(shadow,
                SamplePbrShadowCascade(cascadeIndex + 1, pin.position), blend);
        }
    }

    // shadowStrengthが低いほど、シャドウマップの影も薄くする
    shadow = lerp(1.0f.xxx, shadow, saturate(shadowStrength));
    
    float3 ambient = GetAmbientLighting(lightData);

    float3 iblDiffuse =
        DiffuseIBL(
            N,
            V,
            finalRoughness,
            diffuse_reflectance,
            F0,
            diffuse_iem,
            linearWrap)
        * ambient;

    float3 iblSpecular =
        SpecularIBL(
            N,
            V,
            finalRoughness,
            F0,
            lut_ggx,
            specular_pmrem,
            linearWrap)
        * (transmission > 0.0f ? 1.0f.xxx : ambient);

    // AO適用
    iblDiffuse *= finalAO;
    iblSpecular *= finalAO;

    // 合成（リニア空間）
    float3 color =
        (totalDiffuse + totalSpecular) * shadow
        + iblDiffuse
        + iblSpecular
        + emissive
        + rimEmission;

    uint backgroundWidth, backgroundHeight;
    transmissionBackground.GetDimensions(backgroundWidth, backgroundHeight);
    if (transmission > 0.0f && backgroundWidth > 0 && backgroundHeight > 0)
    {
        // 屈折先のワールド座標を画面 UV に変換する
        float2 screenUV = pin.vertex.xy / float2(backgroundWidth, backgroundHeight);
        float3 refractedDirection = refract(-V, N, 1.0f / indexOfRefraction);
        float3 refractedPosition = pin.position + refractedDirection * refractionDistance;
        float4 projected = mul(float4(refractedPosition, 1.0f), viewProjection);
        float2 refractedUV = projected.xy / max(projected.w, 0.0001f)
            * float2(0.5f, -0.5f) + 0.5f;

        // 画面端では屈折を弱め、端の画素が引き伸ばされるのを防ぐ
        float distanceToEdge = min(min(screenUV.x, screenUV.y),
            min(1.0f - screenUV.x, 1.0f - screenUV.y));
        float distortionWeight = saturate(distanceToEdge * 20.0f);
        float2 backgroundUV = saturate(lerp(screenUV, refractedUV, distortionWeight));
        float3 backgroundColor = transmissionBackground.SampleLevel(linearClamp, backgroundUV, 0).rgb;
        float3 transmissionTint = lerp(1.0f.xxx, saturate(albedo.rgb), 0.35f);

        // 透過率に応じて拡散光を抑え、表面の反射光は残す
        float3 surfaceFresnel = CalcFresnel(F0, saturate(dot(N, V)));
        float3 surfaceColor = (totalDiffuse * (1.0f - transmission) + totalSpecular) * shadow
            + iblDiffuse * (1.0f - transmission) + iblSpecular + emissive * 0.12f;

        // 背景は描画済みなので、表面成分と背景を覆う割合にフォグを適用する
        float fog = fogData.DistanceFogFactor(pin.position, viewPosition);
        float3 backgroundWeight = transmission * (1.0f - surfaceFresnel);
        color = surfaceColor * (1.0f - fog)
            + backgroundColor * transmissionTint * transmission * (1.0f - surfaceFresnel);
        color += fogData.DistanceFogColor() * fog * (1.0f - backgroundWeight);

        // 水中の減衰を適用する背景を合成済みなのでアルファは 1 とする
        color = color * waterTransmittance + deepWaterColor * (1.0f - waterTransmittance);
        return float4(color, 1.0f);
    }

    color = fogData.ApplyDistanceFog(color, pin.position, viewPosition);
    color = color * waterTransmittance + deepWaterColor * (1.0f - waterTransmittance);

    return float4(color, albedo.a);
}

#endif
