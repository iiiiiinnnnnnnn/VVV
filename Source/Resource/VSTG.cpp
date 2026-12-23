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

json SaveVector3(const Vector3& value)
{
	return {value.x, value.y, value.z};
}

json SaveColor(const Color& value)
{
	return {value.x, value.y, value.z, value.w};
}

Vector3 LoadVector3(const json& value)
{
	return {value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>()};
}

Color LoadColor(const json& value)
{
	return {value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>(), value.at(3).get<float>()};
}

json SaveLight(const Light& light)
{
	return {{"name", light.Get_name()}, {"active", light.Is_active()}, {"color", SaveColor(light.Get_color())},
		{"intensity", light.Get_intensity()}, {"position", SaveVector3(light.transform.position)},
		{"rotation", {light.transform.rotation.x, light.transform.rotation.y, light.transform.rotation.z,
						 light.transform.rotation.w}}};
}

void LoadLight(const json& value, Light& light)
{
	light.Set_name(value.at("name").get<std::string>());
	light.Set_active(value.at("active").get<bool>());
	light.Set_color(LoadColor(value.at("color")));
	light.Set_intensity(value.at("intensity").get<float>());
	light.transform.position = LoadVector3(value.at("position"));

	const auto& rotation = value.at("rotation");
	light.transform.rotation = {rotation.at(0).get<float>(), rotation.at(1).get<float>(), rotation.at(2).get<float>(),
		rotation.at(3).get<float>()};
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
		serialDocument.reset();
		lightingJson.clear();
		stageJson.clear();
		terrainSettingsJson.clear();
		navMeshSettingsJson.clear();
		terrainDds.clear();
		serialDocument = std::make_shared<SerialDocument>();
		serialDocument->Load(stream, "VSTG");

		auto& root = serialDocument->root;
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
		loadJson("lighting", lightingJson);
		loadJson("stage", stageJson);
		loadJson("terrainSettings", terrainSettingsJson);
		loadJson("navigationSettings", navMeshSettingsJson);
		SerialInputArchive archive(root);
		archive(CEREAL_NVP(terrainDds));
		error.clear();

		return true;
	}
	catch (const std::exception& exception)
	{
		error = exception.what();

		return false;
	}
}

SerialDocument& VSTG::GetSerialDocument() const
{
	if (!serialDocument) serialDocument = std::make_shared<SerialDocument>();
	else if (serialDocument.use_count() > 1) serialDocument = std::make_shared<SerialDocument>(*serialDocument);
	auto& document = *serialDocument;
	document.type = "VSTG";
	document.root.name = "VSTG";
	document.root.understood = true;

	const auto writeJson = [&](const char* name, const std::string& text) {
		if (!text.empty()) WriteSerialJson(document.root.Field(name), json::parse(text));
	};
	writeJson("lighting", lightingJson);
	writeJson("stage", stageJson);
	writeJson("terrainSettings", terrainSettingsJson);
	if (auto* settings = document.root.Find(SerialNode::FieldId("terrainSettings")))
	{
		std::erase_if(
			settings->children, [](const SerialNode& field) { return field.id == SerialNode::FieldId("decals"); });
	}

	writeJson("navigationSettings", navMeshSettingsJson);
	SerialOutputArchive archive(document.root);
	archive(CEREAL_NVP(terrainDds));

	return document;
}

bool VSTG::Save(const std::filesystem::path& path) const
{
	try
	{
		GetSerialDocument().Save(path);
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
	lightingJson = BuildLightingJson(lights);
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
	if (!lightingJson.empty() && !ApplyLightingJson(lightingJson, lights))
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
	hash ^= stringHash(BuildLightingJson(lights)) + 0x9e3779b9 + (hash << 6) + (hash >> 2);

	return hash;
}

bool VSTG::ApplyLighting(LightManager& lights) const
{
	error.clear();
	if (ApplyLightingJson(lightingJson, lights)) return true;

	if (error.empty()) error = "Lighting settings could not be applied.";

	return false;
}

std::string VSTG::BuildLightingJson(const LightManager& lights) const
{
	json root;
	root["ambient"] = SaveColor(lights.Get_ambientColor());
	root["directionals"] = json::array();

	for (const auto& light : lights.Get_directionalLights())
		if (!light.IsPendingDestroy()) root["directionals"].push_back(SaveLight(light));
	const auto& graphics = Game::Graphics::Instance();
	root["ibl"] = {
		{"skyMap", graphics.Get_skyMapName()}, {"skyIntensity", graphics.GetSkyBoxRenderer()->Get_intensity()}};
	for (const PointLight& light : lights.Get_pointLights())
	{
		if (light.IsPendingDestroy()) continue;

		json value = SaveLight(light);
		value["range"] = light.Get_range();
		root["points"].push_back(std::move(value));
	}

	for (const SpotLight& light : lights.Get_spotLights())
	{
		if (light.IsPendingDestroy()) continue;

		json value = SaveLight(light);
		value["range"] = light.Get_range();
		value["innerCone"] = light.Get_innerConeAngle();
		value["outerCone"] = light.Get_outerConeAngle();
		root["spots"].push_back(std::move(value));
	}

	for (const AreaLight& light : lights.Get_areaLights())
	{
		if (light.IsPendingDestroy()) continue;

		json value = SaveLight(light);
		value["range"] = light.Get_range();
		value["width"] = light.Get_width();
		value["height"] = light.Get_height();
		root["areas"].push_back(std::move(value));
	}

	return root.dump();
}

bool VSTG::ApplyLightingJson(const std::string& text, LightManager& lights) const
{
	try
	{
		const json root = json::parse(text);

		{
			auto& graphics = Game::Graphics::Instance();
			const auto& ibl = root.at("ibl");
			const std::string skyMap = ibl.at("skyMap").get<std::string>();

			const float intensity = ibl.at("skyIntensity").get<float>();
			if (skyMap != graphics.Get_skyMapName() && !graphics.LoadSkyMap(skyMap))
			{
				error = "Could not load the VSTG IBL: " + skyMap;

				return false;
			}

			graphics.GetSkyBoxRenderer()->Set_intensity(intensity);
		}

		lights.Set_ambientColor(LoadColor(root.at("ambient")));

		const auto& directionals = root.at("directionals");
		const size_t count = directionals.size() + root.value("points", json::array()).size() +
							 root.value("spots", json::array()).size() + root.value("areas", json::array()).size();
		if (count > LightData::MaxLights)
		{
			error = "VSTG lighting exceeds the shared limit of 150 lights.";

			return false;
		}

		lights.ClearLights();
		if (directionals.empty()) lights.GetDirectionalLight().Destroy();
		for (size_t i = 0; i < directionals.size(); ++i)
		{
			auto* light = i == 0 ? &lights.GetDirectionalLight() : lights.AddDirectionalLight();
			if (!light) return false;

			LoadLight(directionals[i], *light);
		}

		for (const auto& value : root.value("points", json::array()))
		{
			auto* addedLight = lights.AddPointLight();
			if (!addedLight) return false;

			auto& light = *addedLight;
			LoadLight(value, light);
			light.Set_range(value.at("range").get<float>());
		}

		for (const auto& value : root.value("spots", json::array()))
		{
			auto* addedLight = lights.AddSpotLight();
			if (!addedLight) return false;

			auto& light = *addedLight;
			LoadLight(value, light);
			light.Set_range(value.at("range").get<float>());
			light.Set_innerConeAngle(value.at("innerCone").get<float>());
			light.Set_outerConeAngle(value.at("outerCone").get<float>());
		}

		for (const auto& value : root.value("areas", json::array()))
		{
			auto* addedLight = lights.AddAreaLight();
			if (!addedLight) return false;

			auto& light = *addedLight;
			LoadLight(value, light);
			light.Set_range(value.at("range").get<float>());
			light.Set_width(value.at("width").get<float>());
			light.Set_height(value.at("height").get<float>());
		}

		return true;
	}
	catch (const json::exception& exception)
	{
		error = "Invalid VSTG lighting data: " + std::string(exception.what());

		return false;
	}
}
