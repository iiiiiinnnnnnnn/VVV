#include "VSTG.h"
#include "Core/Foundation/Console.h"

#include "SerialJson.h"
#include "Rendering/Core/Graphics.h"
#include "ResourceManager.h"
#include "ResourcePath.h"
#include "Rendering/Lighting/LightManager.h"
#include "Gameplay/Stage/Component/StageLoader.h"
#include "Rendering/Component/Terrain.h"
#include "Physics/Navigation/NavMeshActor.h"

static void SaveLight(const Light& light, VstgLight& data)
{
	data.name = light.Get_name();
	data.active = light.Is_active();
	data.color = light.Get_color();
	data.intensity = light.Get_intensity();
	data.position = light.transform.position;
	data.rotation = light.transform.rotation;
}

static void LoadLight(const VstgLight& data, Light& light)
{
	light.Set_name(data.name);
	light.Set_active(data.active);
	light.Set_color(data.color);
	light.Set_intensity(data.intensity);
	light.transform.position = data.position;
	light.transform.rotation = data.rotation;
}

// 並び順が同じライトは識別子を引き継いで、知らない項目を残す
template <class T> static void KeepIdentities(const std::vector<T>& previous, std::vector<T>& current)
{
	for (size_t i = 0; i < previous.size() && i < current.size(); ++i)
		current[i].serialIdentity = previous[i].serialIdentity;
}

// 識別子を除いた中身のハッシュ
static void HashNode(const SerialNode& node, size_t& hash)
{
	const std::hash<std::string_view> stringHash;
	const auto combine = [&](std::string_view value) {
		hash ^= stringHash(value) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
	};
	combine(node.name);
	combine({reinterpret_cast<const char*>(node.data.data()), node.data.size()});
	for (const auto& child : node.children) HashNode(child, hash);
}

bool VSTG::Load(const std::filesystem::path& path)
{
	try
	{
		const auto bytes =
			ResourceManager::Instance().LoadFile(ResourcePath::Text(ResourceManager::Instance().ResolveEditPath(
				ResourcePath::Text(path), ResourceManager::ResourceType::Stage)));
		if (!bytes) Console::LogThrow("VSTGが見つかりません: " + ResourcePath::Text(path));

		std::istringstream stream(std::string(bytes->begin(), bytes->end()), std::ios::binary);
		LoadSerial(stream);
		error.clear();

		return true;
	}
	catch (const std::exception& exception)
	{
		error = exception.what();

		return false;
	}
}

void VSTG::ReadSerial(SerialNode& root)
{
	lighting.reset();
	stageJson.clear();
	terrainSettingsJson.clear();
	navMeshSettingsJson.clear();
	terrainDds.clear();
	root.understood = true;

	const auto loadJson = [&](const char* name, std::string& text) {
		auto* field = root.Find(SerialNode::FieldId(name));
		if (!field || field->kind == SerialKind::Deleted) return;

		try
		{
			text = ReadSerialJson(*field).dump();
			field->understood = true;
		}
		catch (const std::exception& exception)
		{
			field->error = exception.what();
		}
	};
	loadJson("stage", stageJson);
	loadJson("terrainSettings", terrainSettingsJson);
	loadJson("navigationSettings", navMeshSettingsJson);

	SerialData archive(root, SerialData::Mode::Read);
	archive(CEREAL_NVP(terrainDds));
	if (auto* field = root.Find(SerialNode::FieldId("lighting")); field && field->kind != SerialKind::Deleted)
	{
		VstgLighting data;
		archive(cereal::make_nvp("lighting", data));
		if (field->error.empty()) lighting = std::move(data);
	}
}

void VSTG::WriteSerial(SerialNode& root)
{
	const auto writeJson = [&](const char* name, const std::string& text) {
		if (!text.empty()) WriteSerialJson(root.Field(name), json::parse(text));
	};
	writeJson("stage", stageJson);
	writeJson("terrainSettings", terrainSettingsJson);
	if (auto* settings = root.Find(SerialNode::FieldId("terrainSettings")))
	{
		std::erase_if(
			settings->children, [](const SerialNode& field) { return field.id == SerialNode::FieldId("decals"); });
	}
	writeJson("navigationSettings", navMeshSettingsJson);

	SerialData archive(root, SerialData::Mode::Write);
	archive(CEREAL_NVP(terrainDds));
	if (lighting) archive(cereal::make_nvp("lighting", *lighting));
}

bool VSTG::Save(const std::filesystem::path& path)
{
	try
	{
		SaveSerial(path);
		error.clear();

		return true;
	}
	catch (const std::exception& exception)
	{
		error = exception.what();

		return false;
	}
}

bool VSTG::Capture(Terrain& terrain, NavMeshActor& navMesh, StageLoader& stageLoader, const LightManager& lights)
{
	if (!terrain.SaveTerrainMemory(terrainDds))
	{
		error = "Terrain could not be encoded.";

		return false;
	}

	stageJson = stageLoader.SaveJsonText();
	auto captured = BuildLighting(lights);
	if (lighting)
	{
		KeepIdentities(lighting->directionals, captured.directionals);
		KeepIdentities(lighting->points, captured.points);
		KeepIdentities(lighting->spots, captured.spots);
		KeepIdentities(lighting->areas, captured.areas);
	}
	lighting = std::move(captured);
	terrainSettingsJson = terrain.SaveSettingsJson();
	navMeshSettingsJson = navMesh.SaveSettingsJson();
	error.clear();

	return true;
}

bool VSTG::Apply(Terrain& terrain, NavMeshActor& navMesh, StageLoader& stageLoader, LightManager& lights) const
{
	if (!terrainSettingsJson.empty() && !terrain.LoadSettingsJson(terrainSettingsJson))
	{
		error = "Terrain settings could not be applied.";

		return false;
	}
	if (!terrainDds.empty() && !terrain.LoadTerrainMemory(terrainDds))
	{
		error = "Terrain data could not be applied.";

		return false;
	}
	if (!navMeshSettingsJson.empty() && !navMesh.LoadSettingsJson(navMeshSettingsJson))
	{
		error = "NavMesh settings could not be applied.";

		return false;
	}
	if (!stageJson.empty()) stageLoader.LoadJsonText(stageJson);
	if (!stageLoader.Get_error().empty())
	{
		error = stageLoader.Get_error();

		return false;
	}
	if (lighting && !ApplyLightingData(lights))
	{
		error = "Lighting settings could not be applied.";

		return false;
	}

	error.clear();

	return true;
}

size_t VSTG::BuildEditorStateHash(
	const Terrain& terrain, const NavMeshActor& navMesh, StageLoader& stageLoader, const LightManager& lights) const
{
	size_t hash = static_cast<size_t>(terrain.GetTerrainDataHash(true));
	const std::hash<std::string> stringHash;
	hash ^= stringHash(terrain.SaveSettingsJson()) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
	hash ^= stringHash(navMesh.SaveSettingsJson()) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
	hash ^= stringHash(stageLoader.SaveJsonText()) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
	auto current = BuildLighting(lights);
	SerialNode node;
	WriteSerialValue(node, current);
	HashNode(node, hash);

	return hash;
}

bool VSTG::ApplyLighting(LightManager& lights) const
{
	error.clear();
	if (lighting && ApplyLightingData(lights)) return true;

	if (error.empty()) error = "Lighting settings could not be applied.";

	return false;
}

VstgLighting VSTG::BuildLighting(const LightManager& lights) const
{
	VstgLighting data;
	data.ambient = lights.Get_ambientColor();

	const auto& graphics = Game::Graphics::Instance();
	data.ibl = {graphics.Get_skyMapName(), graphics.GetSkyBoxRenderer()->Get_intensity()};

	for (const auto& light : lights.Get_directionalLights())
		if (!light.IsPendingDestroy()) SaveLight(light, data.directionals.emplace_back());

	for (const PointLight& light : lights.Get_pointLights())
	{
		if (light.IsPendingDestroy()) continue;

		auto& value = data.points.emplace_back();
		SaveLight(light, value);
		value.range = light.Get_range();
	}

	for (const SpotLight& light : lights.Get_spotLights())
	{
		if (light.IsPendingDestroy()) continue;

		auto& value = data.spots.emplace_back();
		SaveLight(light, value);
		value.range = light.Get_range();
		value.innerCone = light.Get_innerConeAngle();
		value.outerCone = light.Get_outerConeAngle();
	}

	for (const AreaLight& light : lights.Get_areaLights())
	{
		if (light.IsPendingDestroy()) continue;

		auto& value = data.areas.emplace_back();
		SaveLight(light, value);
		value.range = light.Get_range();
		value.width = light.Get_width();
		value.height = light.Get_height();
	}

	return data;
}

bool VSTG::ApplyLightingData(LightManager& lights) const
{
	const auto& data = *lighting;
	const size_t count = data.directionals.size() + data.points.size() + data.spots.size() + data.areas.size();
	if (count > LightData::MaxLights)
	{
		error = "VSTG lighting exceeds the shared limit of 150 lights.";

		return false;
	}

	auto& graphics = Game::Graphics::Instance();
	if (data.ibl.skyMap != graphics.Get_skyMapName() && !graphics.LoadSkyMap(data.ibl.skyMap))
	{
		error = "Could not load the VSTG IBL: " + data.ibl.skyMap;

		return false;
	}
	graphics.GetSkyBoxRenderer()->Set_intensity(data.ibl.skyIntensity);

	lights.Set_ambientColor(data.ambient);
	lights.ClearLights();
	if (data.directionals.empty()) lights.GetDirectionalLight().Destroy();
	for (size_t i = 0; i < data.directionals.size(); ++i)
	{
		auto* light = i == 0 ? &lights.GetDirectionalLight() : lights.AddDirectionalLight();
		if (!light) return false;

		LoadLight(data.directionals[i], *light);
	}

	for (const auto& value : data.points)
	{
		auto* light = lights.AddPointLight();
		if (!light) return false;

		LoadLight(value, *light);
		light->Set_range(value.range);
	}

	for (const auto& value : data.spots)
	{
		auto* light = lights.AddSpotLight();
		if (!light) return false;

		LoadLight(value, *light);
		light->Set_range(value.range);
		light->Set_innerConeAngle(value.innerCone);
		light->Set_outerConeAngle(value.outerCone);
	}

	for (const auto& value : data.areas)
	{
		auto* light = lights.AddAreaLight();
		if (!light) return false;

		LoadLight(value, *light);
		light->Set_range(value.range);
		light->Set_width(value.width);
		light->Set_height(value.height);
	}

	return true;
}
