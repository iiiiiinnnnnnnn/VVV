#pragma once

class Actor;

// 視野や遮蔽物の検知
namespace Sight
{
	struct Settings
	{
		float length = 30.0f;
		float height = 1.0f;
		float targetHeight = 1.0f;
		float horizontalFov = 90.0f;
		float verticalFov = 60.0f;
	};

	struct Result
	{
		bool inAngle = false;
		bool visible = false;

		// デバッグ表示用
		Vector3 start = Vector3::Zero;
		Vector3 end = Vector3::Zero;
		bool hit = false;
	};

	// targetがnullptrでもstartとendは入る
	Result Check(const Actor& owner, const Actor* target, const Settings& settings);
	void DrawDebug(const Actor& owner, const Settings& settings, const Result& result);
}
