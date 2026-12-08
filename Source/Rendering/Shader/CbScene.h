#pragma once

#include "FogData.h"
#include "TimeData.h"
#include "LightData.h"

struct CbScene
{
	Matrix viewProjection;
	Vector3 viewPosition;
	float DUMMY;
	LightData lightData;
	FogData fogData;
	TimeData timeData;
};