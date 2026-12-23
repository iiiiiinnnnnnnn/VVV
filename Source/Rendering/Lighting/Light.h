#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Object.h"
#include "Core/Object/Transform.h"

class LightManager;

class Light : public Object
{
public:
	Light(const std::string& name = "Light", const std::string& tag = "Light", bool active = true, Color color = {1, 1, 1, 1}, float intensity = 1.0f)
		: Object(name, tag, active), color(color), intensity(intensity) {}
	virtual ~Light() = default;

	virtual void DrawGUI() override;

	Transform transform;

	GETTER(color)

	GETTER(intensity)

	const Vector3 GetDirection() const
	{
		return transform.GetForward();
	}

protected:
	virtual void DrawLightSettings();
	friend class LightManager;
	Color color = { 1, 1, 1, 1 };
	float intensity = 1.0f;
	LightManager* lightManager = nullptr;

public:
	SETTER(color)
	SETTER_VALUE(intensity, std::max(value, 0.0f))
};

class DirectionalLight : public Light
{
public:
	DirectionalLight(const std::string& name = "Directional Light", const std::string& tag = "Directional Light", bool active = true, Color color = {1, 1, 1, 1}, float intensity = 1.0f)
		: Light(name, tag, active, color, intensity)
	{
	}

protected:
	void DrawLightSettings() override;
};

class PointLight : public Light
{
public:
	PointLight(const std::string& name = "Point Light", const std::string& tag = "Point Light", bool active = true, Color color = {1, 1, 1, 1}, float range = 10.0f, float intensity = 10.0f)
		: Light(name, tag, active, color, intensity), range(range)
	{
	}

	GETTER(range)

protected:
	void DrawLightSettings() override;
	float range;

public:
	SETTER(range)
};

class SpotLight : public Light
{
public:
	SpotLight(const std::string& name = "Spot Light", const std::string& tag = "Spot Light", bool active = true, Color color = {1, 1, 1, 1}, float range = 10.0f, float innerConeAngle = 0.9f, float outerConeAngle = 0.8f, float intensity = 10.0f)
		: Light(name, tag, active, color, intensity), range(range), innerConeAngle(innerConeAngle), outerConeAngle(outerConeAngle)
	{
	}

	GETTER(range)

	GETTER(innerConeAngle)

	GETTER(outerConeAngle)

protected:
	void DrawLightSettings() override;
	float range;
	float innerConeAngle;
	float outerConeAngle;

public:
	SETTER(range)
	SETTER(innerConeAngle)
	SETTER(outerConeAngle)
};

class AreaLight : public Light
{
public:
	AreaLight(const std::string& name = "Area Light", const std::string& tag = "Area Light", bool active = true, Color color = {1, 1, 1, 1}, float width = 1.0f, float height = 1.0f, float range = 10.0f, float intensity = 10.0f)
		: Light(name, tag, active, color, intensity), width(width), height(height), range(range)
	{
	}

	GETTER(range)

	GETTER(width)

	GETTER(height)

protected:
	void DrawLightSettings() override;
	float range;
	float width;
	float height;

public:
	SETTER(range)
	SETTER(width)
	SETTER(height)
};
