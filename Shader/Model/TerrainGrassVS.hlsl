#ifndef SHADER_MODEL_TERRAINGRASSVS_HLSL
#define SHADER_MODEL_TERRAINGRASSVS_HLSL

#include "Common/TerrainGrass.hlsli"

GS_IN main(VS_IN input)
{
    GS_IN output;
    output.position = input.position;
    output.normal = input.normal;
    output.random = input.random;
    return output;
}

#endif
