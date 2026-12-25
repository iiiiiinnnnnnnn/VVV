#pragma once

namespace MathUtil
{
	inline bool IsFinite(const DirectX::SimpleMath::Vector3& value)
	{
		return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
	}
}
