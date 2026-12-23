#ifndef SHADER_EFFECT_GEOMETRYPARTICLEVS_HLSL
#define SHADER_EFFECT_GEOMETRYPARTICLEVS_HLSL

#include "Common/GeometryParticle.hlsli"

GS_IN main(VS_IN vin)
{
    GS_IN output = (GS_IN) 0;
    
    //  頂点情報をそのまま送る
    output.position = vin.position;
    output.color = vin.color;
    output.size = vin.size;
    output.param = vin.param;
    return output;
}

#endif
