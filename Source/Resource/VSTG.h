#pragma once

#include "Core/Foundation/Property.h"

#include "SerialArchive.h"

class LightManager;
class NavMeshActor;
class StageLoader;
class Terrain;

struct VstgLight
{
	std::string name;
	bool active = true;
	Color color;
	float intensity = 1.0f;
	Vector3 position;
	Quaternion rotation;
	uint64_t serialIdentity = 0;

	template <class Archive> void serialize(Archive& archive)
	{
		archive(CEREAL_NVP(name), CEREAL_NVP(active), CEREAL_NVP(color), CEREAL_NVP(intensity), CEREAL_NVP(position),
			CEREAL_NVP(rotation));
	}
};

struct VstgPointLight : VstgLight
{
	float range = 0.0f;

	template <class Archive> void serialize(Archive& archive)
	{
		VstgLight::serialize(archive);
		archive(CEREAL_NVP(range));
	}
};

struct VstgSpotLight : VstgPointLight
{
	float innerCone = 0.0f;
	float outerCone = 0.0f;

	template <class Archive> void serialize(Archive& archive)
	{
		VstgPointLight::serialize(archive);
		archive(CEREAL_NVP(innerCone), CEREAL_NVP(outerCone));
	}
};

struct VstgAreaLight : VstgPointLight
{
	float width = 0.0f;
	float height = 0.0f;

	template <class Archive> void serialize(Archive& archive)
	{
		VstgPointLight::serialize(archive);
		archive(CEREAL_NVP(width), CEREAL_NVP(height));
	}
};

struct VstgIbl
{
	std::string skyMap;
	float skyIntensity = 1.0f;

	template <class Archive> void serialize(Archive& archive)
	{
		archive(CEREAL_NVP(skyMap), CEREAL_NVP(skyIntensity));
	}
};

struct VstgLighting
{
	Color ambient;
	VstgIbl ibl;
	std::vector<VstgLight> directionals;
	std::vector<VstgPointLight> points;
	std::vector<VstgSpotLight> spots;
	std::vector<VstgAreaLight> areas;

	template <class Archive> void serialize(Archive& archive)
	{
		archive(CEREAL_NVP(ambient), CEREAL_NVP(ibl), CEREAL_NVP(directionals), CEREAL_NVP(points),
			CEREAL_NVP(spots), CEREAL_NVP(areas));
	}
};

class VSTG : public SerialAsset
{
public:
	VSTG() : SerialAsset("VSTG")
	{
	}
	bool Load(const std::filesystem::path& path);
	bool Save(const std::filesystem::path& path);
	bool ApplyLighting(LightManager& lights) const;
	bool Capture(Terrain& terrain, NavMeshActor& navMesh, StageLoader& stageLoader, const LightManager& lights);
	bool Apply(Terrain& terrain, NavMeshActor& navMesh, StageLoader& stageLoader, LightManager& lights) const;
	size_t BuildEditorStateHash(const Terrain& terrain, const NavMeshActor& navMesh, StageLoader& stageLoader,
		const LightManager& lights) const;

	GETTER(error)

private:
	void WriteSerial(SerialNode& root) override;
	void ReadSerial(SerialNode& root) override;
	VstgLighting BuildLighting(const LightManager& lights) const;
	bool ApplyLightingData(LightManager& lights) const;

	std::optional<VstgLighting> lighting;
	std::string stageJson;
	std::string terrainSettingsJson;
	std::string navMeshSettingsJson;
	std::vector<uint8_t> terrainDds;
	mutable std::string error;
};
