#pragma once

#include <cstdlib>
#include <random>
#include "Dx11Kit/Dx11Kit.h"

class Random
{
  public:
	/// <summary>
	/// ランダムな値をFloatで作成(".f"必要)
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static float Range(float min, float max)
	{
		float t = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
		return min + t * (max - min);
	}

	/// <summary>
	/// ランダムな値をIntで作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static int Range(int min, int max)
	{
		return min + rand() % (max - min + 1);
	}

	/// <summary>
	/// ランダムな値をVector3で作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Vector3 RangeVector3(const Vector3& min, const Vector3& max)
	{
		return Vector3(
			Range(min.x, max.x),
			Range(min.y, max.y),
			Range(min.z, max.z));
	}

	/// <summary>
	/// ランダムな値をVector3で作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Vector3 RangeVector3(const Vector3& center, float radius)
	{
		return Vector3(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius),
			Range(center.z - radius, center.z + radius));
	}

	/// <summary>
	/// ランダムな値をVector2で作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Vector2 RangeVector2(const Vector2& min, const Vector2& max)
	{
		return Vector2(
			Range(min.x, max.x),
			Range(min.y, max.y));
	}

	/// <summary>
	/// ランダムな値をVector2で作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Vector2 RangeVector2(const Vector2& center, float radius)
	{
		return Vector2(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius));
	}

	/// <summary>
	/// ランダムな値をQuaternionで作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Quaternion RangeQuaternion(const Quaternion& min, const Quaternion& max)
	{
		return Quaternion(
			Range(min.x, max.x),
			Range(min.y, max.y),
			Range(min.z, max.z),
			Range(min.w, max.w));
	}

	/// <summary>
	/// ランダムな値をQuaternionで作成
	/// </summary>
	/// <param name="min">最小</param>
	/// <param name="max">最大</param>
	/// <returns></returns>
	static Quaternion RangeQuaternion(const Quaternion& center, float radius)
	{
		return Quaternion(
			Range(center.x - radius, center.x + radius),
			Range(center.y - radius, center.y + radius),
			Range(center.z - radius, center.z + radius),
			Range(center.w - radius, center.w + radius));
	}
	
	/// <summary>
	/// 固定シードの乱数列からFloat値を作成（resetで先頭に戻す）
	/// </summary>
	/// <param name="min"></param>
	/// <param name="max"></param>
	/// <param name="reset">乱数列を先頭に戻す</param>
	/// <returns></returns>
	static float FixedRange(float min, float max, bool reset = false)
	{
		static thread_local std::mt19937 random(0x47524153u);
		if (reset) random.seed(0x47524153u);
		return std::uniform_real_distribution<float>(min, max)(random);
	}
};