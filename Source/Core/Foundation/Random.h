#pragma once

#include <cstdlib>
#include "Dx11Kit/Dx11Kit.h"

class Random
{
  public:
	static float Range(float min, float max)
	{
		float t = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
		return min + t * (max - min);
	}

	static int Range(int min, int max)
	{
		return min + rand() % (max - min + 1);
	}

	static Vector3 RangeVector3(const Vector3& min, const Vector3& max)
	{
		return Vector3(
			Range(min.x, max.x),
			Range(min.y, max.y),
			Range(min.z, max.z));
	}

	static Vector3 RangeVector3(const Vector3& center, float radius)
	{
		return Vector3(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius),
			Range(center.z - radius, center.z + radius));
	}

	static Vector2 RangeVector2(const Vector2& min, const Vector2& max)
	{
		return Vector2(
			Range(min.x, max.x),
			Range(min.y, max.y));
	}

	static Vector2 RangeVector2(const Vector2& center, float radius)
	{
		return Vector2(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius));
	}

	static Quaternion RangeQuaternion(const Quaternion& min, const Quaternion& max)
	{
		return Quaternion(
			Range(min.x, max.x),
			Range(min.y, max.y),
			Range(min.z, max.z),
			Range(min.w, max.w));
	}

	static Quaternion RangeQuaternion(const Quaternion& center, float radius)
	{
		return Quaternion(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius),
			Range(center.z - radius, center.z + radius),
			Range(center.w - radius, center.w + radius));
	}
};