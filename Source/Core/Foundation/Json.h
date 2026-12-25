#pragma once

#include "nlohmann/json.hpp"
#include "Core/Object/Transform.h"

using json = nlohmann::json;

// 保存用ヘルパーズ

namespace DirectX::SimpleMath
{
	inline void to_json(json& data, const Vector2& value)
	{
		data = json::array({ value.x, value.y });
	}

	inline void from_json(const json& data, Vector2& value)
	{
		value = { data.at(0).get<float>(), data.at(1).get<float>() };
	}

	inline void to_json(json& data, const Vector3& value)
	{
		data = json::array({ value.x, value.y, value.z });
	}

	inline void from_json(const json& data, Vector3& value)
	{
		value = { data.at(0).get<float>(), data.at(1).get<float>(), data.at(2).get<float>() };
	}

	inline void to_json(json& data, const Vector4& value)
	{
		data = json::array({ value.x, value.y, value.z, value.w });
	}

	inline void from_json(const json& data, Vector4& value)
	{
		value = { data.at(0).get<float>(), data.at(1).get<float>(), data.at(2).get<float>(), data.at(3).get<float>() };
	}

	inline void to_json(json& data, const Quaternion& value)
	{
		data = json::array({ value.x, value.y, value.z, value.w });
	}

	inline void from_json(const json& data, Quaternion& value)
	{
		value = { data.at(0).get<float>(), data.at(1).get<float>(), data.at(2).get<float>(), data.at(3).get<float>() };
	}

	inline void to_json(json& data, const Color& value)
	{
		data = json::array({ value.x, value.y, value.z, value.w });
	}

	inline void from_json(const json& data, Color& value)
	{
		value = { data.at(0).get<float>(), data.at(1).get<float>(), data.at(2).get<float>(), data.at(3).get<float>() };
	}
}

inline void to_json(nlohmann::json& data, const Transform& value)
{
	data = {{"position", value.position}, {"rotation", value.rotation}, {"scale", value.scale}};
}

inline void from_json(const nlohmann::json& data, Transform& value)
{
	data.at("position").get_to(value.position);
	data.at("rotation").get_to(value.rotation);
	data.at("scale").get_to(value.scale);
}
