#pragma once

#include "Core/Foundation/Property.h"
#include <deque>
#include <ranges>

#include "Light.h"
#include "../Shader/LightData.h"

class LightManager
{
public:
	LightManager();

	// 全体
	void Update();
	void Render(const RenderContext& rc);
	void DrawDebug() const;
	void DrawGUI();

	void ClearLights();
	int GetLightCount() const;
	bool CanAddLight() const { return GetLightCount() < LightData::MaxLights; }
	LightData Convert() const;

	// ディレクショナルライト
	DirectionalLight* AddDirectionalLight();
	auto Get_directionalLights() { return std::ranges::subrange(directionalLights.begin(), directionalLights.end()); }
	GETTER(directionalLights)

	DirectionalLight& GetDirectionalLight()
	{
		for (auto& light : directionalLights)
			if (!light.IsPendingDestroy()) return light;
		return directionalLights.front();
	}

	const DirectionalLight& GetDirectionalLight() const
	{
		for (auto& light : directionalLights)
			if (!light.IsPendingDestroy()) return light;
		return directionalLights.front();
	}

	void SetDirectionalLight(const DirectionalLight& light)
	{
		auto& directionalLight = GetDirectionalLight();
		directionalLight.Set_name(light.Get_name());
		directionalLight.Set_active(light.Is_active());
		directionalLight.Set_color(light.Get_color());
		directionalLight.Set_intensity(light.Get_intensity());
		directionalLight.transform = light.transform;
	}

	// ポイントライト
	PointLight* AddPointLight();
	auto Get_pointLights() { return std::ranges::subrange(pointLights.begin(), pointLights.end()); }
	GETTER(pointLights)
	bool RegisterAttachedPointLight(const std::shared_ptr<PointLight>& light);
	void ClearAttachedPointLights() { attachedPointLights.clear(); }

	// スポットライト
	SpotLight* AddSpotLight();
	auto Get_spotLights() { return std::ranges::subrange(spotLights.begin(), spotLights.end()); }
	GETTER(spotLights)

	// エリアライト
	AreaLight* AddAreaLight();
	auto Get_areaLights() { return std::ranges::subrange(areaLights.begin(), areaLights.end()); }
	GETTER(areaLights)

	// 環境光
	GETTER_MUTABLE(ambientColor)

private:
	// 追加してもポインタが壊れないように deque
	std::deque<DirectionalLight> directionalLights;

	std::deque<PointLight> pointLights;
	std::vector<std::weak_ptr<PointLight>> attachedPointLights; // モデルに付いたライト

	std::deque<SpotLight> spotLights;

	std::deque<AreaLight> areaLights;

	Color ambientColor = {1.0f, 1.0f, 1.0f, 1.0f};

public:
	SETTER(ambientColor) // 変数の宣言より後に置く
};
