#pragma once

struct LightData
{
	// ライトの最大数
	static constexpr int MaxLights = 150;

	// すべてのライトの最大数(同じ)
	static constexpr int MaxDirectionalLights = MaxLights;
	static constexpr int MaxPointLights = MaxLights;
	static constexpr int MaxSpotLights = MaxLights;
	static constexpr int MaxAreaLights = MaxLights;

	struct DirectionalLight
	{
		Vector3 direction;
		float DUMMY;

		Color color;
	} directionalLights[MaxDirectionalLights];

	struct PointLight
	{
		Vector3 position;
		float range;

		Color color;
	} pointLights[MaxPointLights];

	struct SpotLight
	{
		Vector3 position;
		float dummy0;

		Vector3 direction;
		float dummy1;

		Color color;

		float range;
		float innerConeAngle;
		float outerConeAngle;
		float dummy2;
	} spotLights[MaxSpotLights];

	struct AreaLight
	{
		Vector3 position;
		float width;

		Vector3 direction;
		float height;

		Vector3 right;
		float range;

		Color color;
	} areaLights[MaxAreaLights];

	Color ambientColor;

	int pointLightCount;
	int spotLightCount;
	int areaLightCount;
	int directionalLightCount;
};
