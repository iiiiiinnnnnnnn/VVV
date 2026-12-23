#pragma once

#include "Core/Foundation/Property.h"
#include <deque>
#include <ranges>

#include "Light.h"
#include "../Shader/LightData.h"

// 普通に管理する用のライトデータ
class LightManager
{
public:
	LightManager();

	void Update();
	void Render(const RenderContext& rc);
	void DrawDebug() const;
	void DrawGUI();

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

	auto Get_pointLights()
	{
		return std::ranges::subrange(pointLights.begin(), pointLights.end());
	}

	GETTER(pointLights)

	auto Get_spotLights()
	{
		return std::ranges::subrange(spotLights.begin(), spotLights.end());
	}

	GETTER(spotLights)

	auto Get_areaLights()
	{
		return std::ranges::subrange(areaLights.begin(), areaLights.end());
	}

	GETTER(areaLights)

	GETTER_MUTABLE(ambientColor)

	void SetDirectionalLight(
		const DirectionalLight& light)
	{
		auto& directionalLight = GetDirectionalLight();
		directionalLight.Set_name(
			light.Get_name());

		directionalLight.Set_active(
			light.Is_active());

		directionalLight.Set_color(
			light.Get_color());

		directionalLight.Set_intensity(
			light.Get_intensity());

		directionalLight.transform =
			light.transform;

	}

	int GetLightCount() const;
	bool CanAddLight() const { return GetLightCount() < LightData::MaxLights; }
	auto Get_directionalLights() { return std::ranges::subrange(directionalLights.begin(), directionalLights.end()); }
	GETTER(directionalLights)
	DirectionalLight* AddDirectionalLight();
	PointLight* AddPointLight();
	SpotLight* AddSpotLight();
	AreaLight* AddAreaLight();
	bool RegisterAttachedPointLight(const std::shared_ptr<PointLight>& light);
	void ClearAttachedPointLights() { attachedPointLights.clear(); }
	void ClearLights();

	LightData Convert() const;

private:
	std::deque<DirectionalLight> directionalLights;

	std::deque<PointLight> pointLights;
	std::vector<std::weak_ptr<PointLight>> attachedPointLights;
	std::deque<SpotLight> spotLights;
	std::deque<AreaLight> areaLights;

	Color ambientColor =
	{
		1.0f,
		1.0f,
		1.0f,
		1.0f
	};

public:
	SETTER(ambientColor)
};
