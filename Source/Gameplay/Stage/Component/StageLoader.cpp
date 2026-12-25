#include "StageLoader.h"

#include <ProfileKit/ProfileKit.h>

#include "IconsFontAwesome5.h"
#include "Gameplay/Stage/Stage.h"
#include "Gameplay/Camera/Camera.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Effect/Effect.h"
#include "Rendering/Effect/EffectManager.h"
#include "Resource/ResourceManager.h"
#include "Resource/ResourcePath.h"
#include "Application/Time/GameTime.h"
#include "Gameplay/Actor/ActorManager.h"
#include "Gameplay/Actor/Spawner.h"
#include "Gameplay/Actor/Water.h"
#include "Physics/Collider/BoxCollider.h"
#include "Physics/Collider/MeshCollider.h"
#include "Physics/RigidBody/Rigidbody.h"
#include "Rendering/Component/VMDLModelComponent.h"
#include "Rendering/Component/VMDL.h"

namespace
{
	constexpr uint32_t StageDataVersion = 1;
	constexpr const char* PlacementColliderName = "PLACEMENT";
	constexpr float MinimumAreaScale = 0.02f;

	template <typename Container>
	int Count(const Container& container)
	{
		return static_cast<int>(container.size());
	}

	template <typename Container>
	bool IsValidIndex(int index, const Container& container)
	{
		return index >= 0 && index < Count(container);
	}

	std::string GetModelName(const std::string& modelPath)
	{
		return ResourcePath::Text(ResourcePath::Path(modelPath).stem());
	}

	std::string ToModelPath(const std::string& modelPath)
	{
		return ResourceManager::ShortResourcePath(modelPath, ResourceManager::ResourceType::Model);
	}

	std::string MakeDuplicateNameError(const std::filesystem::path& first, const std::filesystem::path& second)
	{
		return "Duplicate VMDL filename: " + ResourcePath::Text(second.stem()) + " (" + ResourcePath::Text(first) +
			   " / " + ResourcePath::Text(second) + ")";
	}

	void ClampAreaScale(Transform& transform)
	{
		transform.scale = Vector3::Max(transform.scale, Vector3(MinimumAreaScale));
	}

	Matrix MakeRotationScale(const Transform& transform)
	{
		return Matrix::CreateScale(transform.scale) * Matrix::CreateFromQuaternion(transform.rotation);
	}

	Matrix MakeRootOffset(VMDLModel& model)
	{
		return Matrix::CreateTranslation(model.Get_vmdlExtensionData().rootOffset);
	}

	void LoadWaterSettingsJson(const json& waterJson, WaterRenderer::Settings& settings)
	{
		settings.shallowColor = waterJson.value("shallowColor", settings.shallowColor);
		settings.deepColor = waterJson.value("deepColor", settings.deepColor);
		settings.waveScale = waterJson.value("waveScale", settings.waveScale);
		settings.waveSpeed = waterJson.value("waveSpeed", settings.waveSpeed);
		settings.waveStrength = waterJson.value("waveStrength", settings.waveStrength);
		settings.fresnelPower = waterJson.value("fresnelPower", settings.fresnelPower);
		settings.fresnelStrength = waterJson.value("fresnelStrength", settings.fresnelStrength);
		settings.opacity = waterJson.value("opacity", settings.opacity);
		settings.shoreFadeDistance = waterJson.value("shoreFadeDistance", settings.shoreFadeDistance);
	}

	json SaveWaterSettingsJson(const WaterRenderer::Settings& settings)
	{
		json waterJson;
		waterJson["shallowColor"] = settings.shallowColor;
		waterJson["deepColor"] = settings.deepColor;
		waterJson["waveScale"] = settings.waveScale;
		waterJson["waveSpeed"] = settings.waveSpeed;
		waterJson["waveStrength"] = settings.waveStrength;
		waterJson["fresnelPower"] = settings.fresnelPower;
		waterJson["fresnelStrength"] = settings.fresnelStrength;
		waterJson["opacity"] = settings.opacity;
		waterJson["shoreFadeDistance"] = settings.shoreFadeDistance;

		return waterJson;
	}

	// 生成対象の指定がない配置物
	std::shared_ptr<Actor> CreateDefaultProp(
		const std::string& name, const std::string& modelPath, const Transform& transform)
	{
		auto actor = std::make_shared<Actor>(name, "Prop", true, transform);

		auto vmdl = actor->AddComponent<VMDL>(modelPath);
		vmdl->Awake();
		vmdl->Get_renderer()->Set_attachmentLayerId(Layers::Get("Prop"));

		auto* rigidbody = actor->AddComponent<RigidbodyStatic>();
		actor->AddComponent<MeshCollider>(Layers::Get("Prop"), rigidbody, vmdl->Get_sharedModel());

		return actor;
	}

	// nearestDistanceより手前の面に当たったら更新する
	bool RaycastModel(VMDLModel& model, const Matrix& modelTransform, const DirectX::SimpleMath::Ray& ray,
		float& nearestDistance, Vector3& normal)
	{
		model.UpdateTransform(modelTransform);
		const Matrix renderScale = model.GetRenderScaleTransform();
		bool hit = false;

		for (const VMDLModel::Mesh& mesh : model.Get_meshes())
		{
			if (!mesh.isDraw || mesh.indices.size() < 3) continue;

			const Matrix vertexTransform = (mesh.node ? mesh.node->worldTransform : modelTransform) * renderScale;

			for (size_t index = 0; index + 2 < mesh.indices.size(); index += 3)
			{
				const uint32_t index0 = mesh.indices[index];
				const uint32_t index1 = mesh.indices[index + 1];
				const uint32_t index2 = mesh.indices[index + 2];
				if (index0 >= mesh.vertices.size() || index1 >= mesh.vertices.size() || index2 >= mesh.vertices.size())
					continue;

				const Vector3 vertex0 = Vector3::Transform(mesh.vertices[index0].position, vertexTransform);
				const Vector3 vertex1 = Vector3::Transform(mesh.vertices[index1].position, vertexTransform);
				const Vector3 vertex2 = Vector3::Transform(mesh.vertices[index2].position, vertexTransform);

				float distance = 0.0f;
				if (!ray.Intersects(vertex0, vertex1, vertex2, distance) || distance >= nearestDistance) continue;

				Vector3 faceNormal = (vertex1 - vertex0).Cross(vertex2 - vertex0);
				if (faceNormal.LengthSquared() < 0.000001f) continue;

				// 法線はレイの手前側に向ける
				faceNormal.Normalize();
				if (faceNormal.Dot(ray.direction) > 0.0f) faceNormal = -faceNormal;

				normal = faceNormal;
				nearestDistance = distance;
				hit = true;
			}
		}

		return hit;
	}

	bool ComputeModelBounds(VMDLModel& model, DirectX::BoundingBox& bounds)
	{
		model.UpdateTransform(MakeRootOffset(model));
		const Matrix renderScale = model.GetRenderScaleTransform();

		Vector3 minimum(std::numeric_limits<float>::max());
		Vector3 maximum(std::numeric_limits<float>::lowest());
		bool hasVertex = false;

		for (const VMDLModel::Mesh& mesh : model.Get_meshes())
		{
			if (!mesh.isDraw || !mesh.node) continue;

			const Matrix vertexTransform = mesh.node->worldTransform * renderScale;

			for (const VMDLModel::Vertex& vertex : mesh.vertices)
			{
				const Vector3 position = Vector3::Transform(vertex.position, vertexTransform);
				minimum = Vector3::Min(minimum, position);
				maximum = Vector3::Max(maximum, position);
				hasVertex = true;
			}
		}

		if (!hasVertex) return false;

		bounds.Center = (minimum + maximum) * 0.5f;
		bounds.Extents = (maximum - minimum) * 0.5f;

		return true;
	}
}

// 生成と更新

StageLoader::StageLoader(Object* owner, Stage* stage, std::filesystem::path jsonPath)
	: Component(owner), stage(stage), jsonPath(jsonPath)
{
}

StageLoader::StageLoader(Object* owner, Stage* stage, const std::string& jsonText, bool fromMemory)
	: Component(owner), stage(stage), jsonText(jsonText)
{
}

StageLoader::~StageLoader()
{
	StopEffects();
}

void StageLoader::OnAwake()
{
	PROFILE_FUNCTION();
	LoadJson();
}

void StageLoader::Update()
{
	PROFILE_FUNCTION();

	for (EffectData& value : effects) UpdateEffect(value);
	ApplyWorldWaterData();
	for (int index = 0; index < Count(blockedAreas); ++index) ApplyBlockedAreaData(index);

	for (int index = 0; index < Count(propDataList); ++index)
	{
		PropData& prop = propDataList[index];
		if (!prop.model) prop.model = LoadPropModel(prop.modelPath);
		if (!prop.model) continue;

		prop.model->UpdateTransform(prop.transform.GetMatrix());

		if (!IsValidIndex(index, addedPropActors)) continue;

		// 外で破棄されたアクターは参照を外す
		Actor*& actor = addedPropActors[index];
		if (actor && !stage->Get_actorManager().Contains(actor)) actor = nullptr;

		ApplyPropData(actor, prop);
		ConfigureSpawner(actor, prop);

		if (actor && !prop.editorPreview && !prop.initialSpawned)
		{
			Spawner* spawner = actor->GetComponent<Spawner>();
			if (spawner && spawner->Summon()) prop.initialSpawned = true;
		}
	}
}

// 読み込みと保存

void StageLoader::LoadJson()
{
	PROFILE_FUNCTION();
	error.clear();

	// 文字列が指定されていなければファイルから読む
	std::ifstream file;
	std::istringstream memory(jsonText);
	std::istream* input = &memory;

	if (jsonText.empty())
	{
		if (!std::filesystem::exists(jsonPath)) return;

		file.open(jsonPath);
		if (!file) return;

		input = &file;
	}

	json root;

	try
	{
		*input >> root;
	}
	catch (const json::parse_error&)
	{
		return;
	}

	if (!root.is_object() || root.value("version", 0u) != StageDataVersion) return;

	// 同じファイル名のモデルが別の場所にあると区別できない
	std::map<std::string, std::filesystem::path> modelNames;

	for (const auto& prop : root.value("props", json::array()))
	{
		const auto path = ResourcePath::Path(prop.value("modelPath", std::string())).lexically_normal();
		if (path.empty()) continue;

		auto [found, inserted] = modelNames.emplace(ResourcePath::Text(path.stem()), path);
		if (inserted || found->second == path) continue;

		error = MakeDuplicateNameError(found->second, path);
		return;
	}

	ClearStage();
	LoadWorldWater(root);
	LoadPlayerStarts(root);
	LoadBlockedAreas(root);
	LoadProps(root);
	LoadEffects(root);
	CreateWorldWaterActor();
}

void StageLoader::LoadJsonText(const std::string& text)
{
	PROFILE_FUNCTION();
	jsonText = text;
	jsonPath.clear();
	LoadJson();
}

void StageLoader::ClearStage()
{
	StopEffects();
	ClearEditorSelection();
	DestroyWorldWaterActor();

	for (Actor* actor : blockedAreaActors)
		if (actor) actor->Destroy();
	for (Actor* actor : addedPropActors) DestroyPropActor(actor);

	blockedAreaActors.clear();
	addedPropActors.clear();

	propDataList.clear();
	playerStartTransforms.clear();
	blockedAreas.clear();
	worldWater = WorldWaterData{};
}

void StageLoader::LoadWorldWater(const json& root)
{
	if (!root.contains("worldWater") || !root["worldWater"].is_object()) return;

	const json& waterJson = root["worldWater"];
	worldWater.enabled = waterJson.value("enabled", false);
	worldWater.transform = waterJson.value("transform", worldWater.transform);

	if (waterJson.contains("settings") && waterJson["settings"].is_object())
		LoadWaterSettingsJson(waterJson["settings"], worldWater.settings);
}

void StageLoader::LoadPlayerStarts(const json& root)
{
	for (const auto& playerStartJson : root.value("playerStarts", json::array()))
	{
		if (!playerStartJson.is_object()) continue;

		Transform playerStart = playerStartJson.get<Transform>();
		playerStart.scale = Vector3::One;
		playerStartTransforms.push_back(playerStart);
	}
}

void StageLoader::LoadBlockedAreas(const json& root)
{
	for (const auto& areaJson : root.value("blockedAreas", json::array()))
	{
		if (!areaJson.is_object()) continue;

		BlockedAreaData area;
		area.name = areaJson.value("name", area.name);
		area.transform = areaJson.value("transform", area.transform);
		ClampAreaScale(area.transform);

		blockedAreas.push_back(std::move(area));
		blockedAreaActors.push_back(CreateBlockedAreaActor(blockedAreas.back()));
	}
}

void StageLoader::LoadProps(const json& root)
{
	for (const auto& propJson : root.value("props", json::array()))
	{
		PropData propData;
		propData.modelPath = ToModelPath(propJson.value("modelPath", ""));
		if (!stage->ShouldLoadStageProp(propData.modelPath)) continue;

		propData.transform = propJson.value("transform", propData.transform);
		propData.spawnTag = propJson.value("spawnTag", std::string());
		propData.editorPreview = editorModels != nullptr;
		if (!propData.modelPath.empty()) propData.model = LoadPropModel(propData.modelPath);

		propDataList.push_back(std::move(propData));

		// モデルがない配置物も並びを揃えるためにnullptrを入れる
		PropData& added = propDataList.back();
		addedPropActors.push_back(added.model ? CreatePropActor(added) : nullptr);
	}
}

void StageLoader::LoadEffects(const json& root)
{
	for (const auto& effectJson : root.value("effects", json::array()))
	{
		if (!effectJson.is_object()) continue;

		EffectData value;
		value.effectName = effectJson.value("effectName", std::string());
		value.loop = effectJson.value("loop", true);
		value.transform = effectJson.value("transform", value.transform);
		if (value.effectName.empty()) continue;

		effects.push_back(std::move(value));
		UpdateEffect(effects.back());
	}
}

std::string StageLoader::SaveJsonText()
{
	// パスを空にしてファイルへの書き出しを止める
	const std::filesystem::path previousPath = jsonPath;
	jsonPath.clear();
	SaveJson();
	jsonPath = previousPath;

	return jsonText;
}

void StageLoader::SaveJson()
{
	json root;
	root["version"] = StageDataVersion;
	root["worldWater"]["enabled"] = worldWater.enabled;
	root["worldWater"]["transform"] = worldWater.transform;
	root["worldWater"]["settings"] = SaveWaterSettingsJson(worldWater.settings);

	root["playerStarts"] = json::array();
	for (Transform playerStart : playerStartTransforms)
	{
		playerStart.scale = Vector3::One;
		root["playerStarts"].push_back(playerStart);
	}

	root["blockedAreas"] = json::array();
	for (const BlockedAreaData& area : blockedAreas)
	{
		json areaJson;
		areaJson["name"] = area.name;
		areaJson["transform"] = area.transform;
		root["blockedAreas"].push_back(std::move(areaJson));
	}

	root["effects"] = json::array();
	for (const EffectData& value : effects)
	{
		json effectJson;
		effectJson["effectName"] = value.effectName;
		effectJson["loop"] = value.loop;
		effectJson["transform"] = value.transform;
		root["effects"].push_back(std::move(effectJson));
	}

	root["props"] = json::array();
	for (const PropData& propData : propDataList)
	{
		json propJson;
		propJson["transform"] = propData.transform;
		propJson["modelPath"] = ToModelPath(propData.modelPath);
		propJson["spawnTag"] = propData.spawnTag;
		root["props"].push_back(std::move(propJson));
	}

	jsonText = root.dump(4);
	if (jsonPath.empty()) return;

	if (jsonPath.has_parent_path()) std::filesystem::create_directories(jsonPath.parent_path());

	std::ofstream file(jsonPath);
	if (file) file << jsonText;
}

// プレイヤー初期位置とスポナー

const Transform& StageLoader::GetRandomPlayerStartTransform() const
{
	static std::mt19937 generator(std::random_device{}());
	std::uniform_int_distribution<size_t> distribution(0, playerStartTransforms.size() - 1);

	return playerStartTransforms[distribution(generator)];
}

void StageLoader::RegisterSpawnerFactory(const std::string& entityName, SpawnerFactory factory)
{
	if (entityName.empty() || !factory) return;

	spawnerFactories[entityName] = std::move(factory);

	for (int index = 0; index < Count(propDataList) && index < Count(addedPropActors); ++index)
		ConfigureSpawner(addedPropActors[index], propDataList[index]);
}

std::vector<Spawner*> StageLoader::GetSpawners(std::string_view entityName) const
{
	std::vector<Spawner*> result;

	for (Actor* actor : addedPropActors)
	{
		if (!actor || !stage->Get_actorManager().Contains(actor)) continue;

		Spawner* spawner = actor->GetComponent<Spawner>();
		if (!spawner || !spawner->Is_active()) continue;
		if (!entityName.empty() && spawner->Get_entityName() != entityName) continue;

		result.push_back(spawner);
	}

	return result;
}

// 配置物

std::shared_ptr<VMDLModel> StageLoader::LoadPropModel(const std::string& modelPath) const
{
	if (editorModels)
	{
		const auto found = editorModels->find(ResourceManager::Instance().ResolvePath(
			ResourceManager::Instance().ResolveResourcePath(modelPath, ResourceManager::ResourceType::Model)));
		if (found == editorModels->end() || !found->second) return nullptr;

		return found->second->CloneRuntimeInstance(true);
	}

	// ゲーム用の配置物は、テクスチャ本体を共有して複製する
	return ResourceManager::Instance().LoadModel(modelPath, true);
}

bool StageLoader::ValidateModelName(const std::string& modelPath, const std::string& replacedPath)
{
	error.clear();

	const auto path = ResourcePath::Path(ToModelPath(modelPath)).lexically_normal();

	for (const PropData& prop : propDataList)
	{
		if (prop.modelPath == replacedPath) continue;

		const auto existing = ResourcePath::Path(ToModelPath(prop.modelPath)).lexically_normal();
		if (existing == path || existing.stem() != path.stem()) continue;

		error = MakeDuplicateNameError(existing, path);
		return false;
	}

	return true;
}

Actor* StageLoader::CreatePropActor(PropData& propData)
{
	auto actor = std::make_shared<Actor>(
		GetModelName(propData.modelPath) + "(Spawner)", "Prop", true, propData.transform);

	if (propData.editorPreview)
	{
		auto renderer = actor->AddComponent<VMDLModelComponent>(propData.model);
		renderer->Set_attachmentLayerId(Layers::Get("Prop"));
	}

	Actor* result = actor.get();
	ApplyPropData(result, propData);
	ConfigureSpawner(result, propData);
	stage->Get_actorManager().Register(actor);

	return result;
}

void StageLoader::ApplyPropData(Actor* actor, PropData& propData)
{
	if (!actor) return;

	const bool scaleChanged = (actor->transform.scale - propData.transform.scale).LengthSquared() > 0.000001f;
	actor->transform = propData.transform;

	if (Rigidbody* rigidbody = actor->GetComponent<Rigidbody>())
	{
		rigidbody->SetPosition(propData.transform.position);
		rigidbody->SetRotation(propData.transform.rotation);
	}

	if (!scaleChanged) return;

	if (MeshCollider* collider = actor->GetComponent<MeshCollider>()) collider->UpdateShape();
}

void StageLoader::ConfigureSpawner(Actor* actor, const PropData& propData)
{
	if (!actor) return;

	const std::string name = GetModelName(propData.modelPath);
	Spawner* spawner = actor->GetComponent<Spawner>();
	if (!spawner) spawner = actor->AddComponent<Spawner>(name);

	actor->Set_spawnTag(propData.spawnTag);
	spawner->Set_spawnTag(propData.spawnTag);
	spawner->Set_summonTransform(propData.transform);

	if (propData.editorPreview)
	{
		spawner->Set_factory({});
		return;
	}

	// SpawnTag、モデル名の順で生成処理を探す
	auto factory = spawnerFactories.find(propData.spawnTag);
	if (factory == spawnerFactories.end()) factory = spawnerFactories.find(name);

	if (factory != spawnerFactories.end())
	{
		spawner->Set_factory([create = factory->second, path = propData.modelPath, tag = propData.spawnTag](
								 const Transform& transform) { return create(transform, path, tag); });
	}
	else
	{
		spawner->Set_factory([name, path = propData.modelPath](
								 const Transform& transform) { return CreateDefaultProp(name, path, transform); });
	}
}

void StageLoader::DestroyPropActor(Actor* actor)
{
	if (!actor || !stage->Get_actorManager().Contains(actor)) return;

	if (Spawner* spawner = actor->GetComponent<Spawner>()) spawner->ClearSummonedActors();
	actor->Destroy();
}

Vector3 StageLoader::GetPropPlacementOffset(VMDLModel& model)
{
	model.UpdateTransform(MakeRootOffset(model));

	for (const VMDLModel::VmdlCollider& collider : model.Get_vmdlExtensionData().colliders)
	{
		if (collider.name != PlacementColliderName || !IsValidIndex(collider.nodeIndex, model.Get_nodes())) continue;

		const Matrix offset = collider.transform.ToMatrix();

		return model.GetScaledAttachmentTransform(offset * model.Get_nodes()[collider.nodeIndex].worldTransform)
			.Translation();
	}

	return Vector3::Zero;
}

bool StageLoader::GetPropWorldBounds(PropData& propData, DirectX::BoundingBox& worldBounds)
{
	if (!propData.model) propData.model = LoadPropModel(propData.modelPath);
	if (!propData.model) return false;

	auto bounds = editorSelectionBounds.find(propData.modelPath);
	if (bounds == editorSelectionBounds.end())
	{
		DirectX::BoundingBox localBounds;
		if (!ComputeModelBounds(*propData.model, localBounds)) return false;

		bounds = editorSelectionBounds.emplace(propData.modelPath, localBounds).first;
	}

	bounds->second.Transform(worldBounds, propData.transform.GetMatrix());

	return true;
}

// 侵入不可エリア

Actor* StageLoader::CreateBlockedAreaActor(BlockedAreaData& area)
{
	auto actor = std::make_shared<Actor>(area.name, "BlockedArea");
	actor->transform.position = area.transform.position;
	actor->transform.rotation = area.transform.rotation;
	actor->transform.scale = Vector3::One;

	RigidbodyStatic* rigidbody = actor->AddComponent<RigidbodyStatic>();
	const Vector3 halfSize = area.transform.scale * 0.5f;
	actor->AddComponent<BoxCollider>(Layers::Get("Terrain"), rigidbody, halfSize);

	Actor* result = actor.get();
	stage->Get_actorManager().Register(std::move(actor));

	return result;
}

void StageLoader::ApplyBlockedAreaData(int index)
{
	if (!IsValidIndex(index, blockedAreas) || !IsValidIndex(index, blockedAreaActors)) return;

	Actor* actor = blockedAreaActors[index];
	if (!actor) return;

	BlockedAreaData& area = blockedAreas[index];
	ClampAreaScale(area.transform);
	actor->Set_name(area.name);
	actor->transform.position = area.transform.position;
	actor->transform.rotation = area.transform.rotation;

	if (Rigidbody* rigidbody = actor->GetComponent<Rigidbody>())
	{
		rigidbody->SetPosition(area.transform.position);
		rigidbody->SetRotation(area.transform.rotation);
	}

	if (BoxCollider* collider = actor->GetComponent<BoxCollider>()) collider->Set_size(area.transform.scale * 0.5f);
}

// ワールド水面

void StageLoader::CreateWorldWaterActor()
{
	DestroyWorldWaterActor();

	auto actor = std::make_shared<Water>(worldWater.transform, worldWater.settings);
	worldWaterActor = actor.get();
	stage->Get_actorManager().Register(actor);
	ApplyWorldWaterData();
}

void StageLoader::DestroyWorldWaterActor()
{
	if (!worldWaterActor) return;

	worldWaterActor->Destroy();
	worldWaterActor = nullptr;
}

void StageLoader::ApplyWorldWaterData()
{
	if (!worldWaterActor) return;

	worldWaterActor->ApplySettings(worldWater.enabled, worldWater.transform, worldWater.settings);
}

// エフェクト

void StageLoader::UpdateEffect(EffectData& value)
{
	if (!value.effect) value.effect = EffectManager::Instance().LoadEffect(value.effectName);
	if (!value.effect || !value.effect->Is_valid()) return;

	auto manager = EffectManager::Instance().Get_effekseerManager();
	if (!manager) return;

	if (!value.started || (value.loop && !manager->Exists(value.handle)))
	{
		value.handle = value.effect->Play(value.transform.position);
		value.started = true;
	}

	if (value.handle >= 0) value.effect->SetTransform(value.handle, value.transform.GetMatrix());
}

void StageLoader::StopEffect(EffectData& value)
{
	if (value.effect && value.handle >= 0) value.effect->Stop(value.handle);
}

void StageLoader::StopEffects()
{
	for (EffectData& value : effects) StopEffect(value);
	effects.clear();
}

// エディタでの追加と削除

bool StageLoader::AddEditorProp(const std::string& modelPath, const Vector3& terrainPoint, const Quaternion& rotation)
{
	if (!ValidateModelName(modelPath)) return false;

	PropData propData;
	propData.modelPath = ToModelPath(modelPath);
	propData.editorPreview = editorModels != nullptr;
	propData.model = LoadPropModel(modelPath);
	if (!propData.model) return false;

	propData.transform.rotation = rotation;
	BuildEditorPropTransform(*propData.model, terrainPoint, propData.transform);

	propDataList.push_back(std::move(propData));
	addedPropActors.push_back(CreatePropActor(propDataList.back()));
	SelectEditorObject(EditorObjectType::Prop, Count(propDataList) - 1);

	return true;
}

bool StageLoader::BuildEditorPropTransform(VMDLModel& model, const Vector3& placementPoint, Transform& transform)
{
	// PLACEMENTの位置が指定した点に来るようにする
	transform.position =
		placementPoint - Vector3::TransformNormal(GetPropPlacementOffset(model), MakeRotationScale(transform));

	return true;
}

void StageLoader::SetEditorPlayerStart(const Vector3& terrainPoint)
{
	Transform playerStart;
	playerStart.position = terrainPoint;
	playerStart.scale = Vector3::One;
	playerStartTransforms.push_back(playerStart);
	SelectEditorObject(EditorObjectType::PlayerStart, Count(playerStartTransforms) - 1);
}

void StageLoader::AddEditorBlockedArea()
{
	BlockedAreaData area;
	area.name = "侵入不可エリア " + std::to_string(blockedAreas.size() + 1);
	area.transform.scale = {4.0f, 3.0f, 4.0f};

	blockedAreas.push_back(std::move(area));
	blockedAreaActors.push_back(CreateBlockedAreaActor(blockedAreas.back()));
	SelectEditorObject(EditorObjectType::BlockedArea, Count(blockedAreas) - 1);
}

void StageLoader::AddEditorEffect(const std::string& effectName, const Vector3& position)
{
	EffectData value;
	value.effectName = effectName;
	value.transform.position = position;

	effects.push_back(std::move(value));
	UpdateEffect(effects.back());
	SelectEditorObject(EditorObjectType::Effect, Count(effects) - 1);
}

std::vector<std::string> StageLoader::GetMissingModelPaths() const
{
	std::set<std::string> uniquePaths;

	for (const PropData& propData : propDataList)
		if (!propData.model && !propData.modelPath.empty()) uniquePaths.insert(propData.modelPath);

	return {uniquePaths.begin(), uniquePaths.end()};
}

bool StageLoader::ReplaceMissingModelPath(const std::string& missingPath, const std::string& replacementPath)
{
	if (missingPath.empty() || replacementPath.empty()) return false;
	if (!ValidateModelName(replacementPath, missingPath)) return false;

	std::shared_ptr<VMDLModel> replacement = LoadPropModel(replacementPath);
	if (!replacement) return false;

	bool replaced = false;

	for (int index = 0; index < Count(propDataList); ++index)
	{
		PropData& propData = propDataList[index];
		if (propData.modelPath != missingPath) continue;

		propData.initialSpawned = false;
		propData.modelPath = ToModelPath(replacementPath);
		propData.model = replacement->CloneRuntimeInstance(true);

		if (IsValidIndex(index, addedPropActors))
		{
			DestroyPropActor(addedPropActors[index]);
			addedPropActors[index] = CreatePropActor(propData);
		}

		replaced = true;
	}

	return replaced;
}

void StageLoader::RemovePropsWithModelPath(const std::string& modelPath)
{
	for (int index = Count(propDataList) - 1; index >= 0; --index)
	{
		if (propDataList[index].modelPath != modelPath) continue;

		if (IsValidIndex(index, addedPropActors))
		{
			DestroyPropActor(addedPropActors[index]);
			addedPropActors.erase(addedPropActors.begin() + index);
		}

		propDataList.erase(propDataList.begin() + index);
	}

	ClearEditorSelection();
}

bool StageLoader::DeleteSelectedEditorObject()
{
	const int index = selectedEditorObjectIndex;

	switch (selectedEditorObjectType)
	{
	case EditorObjectType::Prop:
		if (!IsValidIndex(index, propDataList)) return false;

		if (IsValidIndex(index, addedPropActors))
		{
			DestroyPropActor(addedPropActors[index]);
			addedPropActors.erase(addedPropActors.begin() + index);
		}
		propDataList.erase(propDataList.begin() + index);
		break;

	case EditorObjectType::BlockedArea:
		if (!IsValidIndex(index, blockedAreas)) return false;

		if (IsValidIndex(index, blockedAreaActors))
		{
			if (blockedAreaActors[index]) blockedAreaActors[index]->Destroy();
			blockedAreaActors.erase(blockedAreaActors.begin() + index);
		}
		blockedAreas.erase(blockedAreas.begin() + index);
		break;

	case EditorObjectType::PlayerStart:
		if (!IsValidIndex(index, playerStartTransforms)) return false;

		playerStartTransforms.erase(playerStartTransforms.begin() + index);
		break;

	case EditorObjectType::Effect:
		if (!IsValidIndex(index, effects)) return false;

		StopEffect(effects[index]);
		effects.erase(effects.begin() + index);
		break;

	case EditorObjectType::WorldWater:
		// 水面は消さずに無効にする
		if (!worldWater.enabled) return false;

		worldWater.enabled = false;
		ApplyWorldWaterData();
		break;

	default:
		return false;
	}

	ClearEditorSelection();

	return true;
}

// エディタでの選択

std::vector<StageLoader::EditorObjectReference> StageLoader::GetEditorObjects()
{
	std::vector<EditorObjectReference> objects;
	objects.reserve(1 + playerStartTransforms.size() + blockedAreas.size() + propDataList.size() + effects.size());

	objects.push_back({EditorObjectType::WorldWater, 0, &worldWater.transform});
	for (int index = 0; index < Count(playerStartTransforms); ++index)
		objects.push_back({EditorObjectType::PlayerStart, index, &playerStartTransforms[index]});
	for (int index = 0; index < Count(blockedAreas); ++index)
		objects.push_back({EditorObjectType::BlockedArea, index, &blockedAreas[index].transform});
	for (int index = 0; index < Count(propDataList); ++index)
		objects.push_back({EditorObjectType::Prop, index, &propDataList[index].transform});
	for (int index = 0; index < Count(effects); ++index)
		objects.push_back({EditorObjectType::Effect, index, &effects[index].transform});

	return objects;
}

bool StageLoader::SelectEditorObject(EditorObjectType type, int index)
{
	bool valid = false;

	switch (type)
	{
	case EditorObjectType::WorldWater: valid = index == 0; break;
	case EditorObjectType::PlayerStart: valid = IsValidIndex(index, playerStartTransforms); break;
	case EditorObjectType::BlockedArea: valid = IsValidIndex(index, blockedAreas); break;
	case EditorObjectType::Prop: valid = IsValidIndex(index, propDataList); break;
	case EditorObjectType::Effect: valid = IsValidIndex(index, effects); break;
	default: break;
	}

	if (!valid) return false;

	selectedEditorObjectType = type;
	selectedEditorObjectIndex = index;

	return true;
}

bool StageLoader::SelectEditorActor(const Actor* actor)
{
	if (!actor) return false;

	if (actor == worldWaterActor) return SelectEditorObject(EditorObjectType::WorldWater, 0);

	for (int index = 0; index < Count(addedPropActors); ++index)
		if (addedPropActors[index] == actor) return SelectEditorObject(EditorObjectType::Prop, index);
	for (int index = 0; index < Count(blockedAreaActors); ++index)
		if (blockedAreaActors[index] == actor) return SelectEditorObject(EditorObjectType::BlockedArea, index);

	return false;
}

bool StageLoader::SelectEditorObjectAtRay(const Vector3& origin, const Vector3& direction)
{
	if (direction.LengthSquared() < 0.000001f) return false;

	Vector3 normalizedDirection = direction;
	normalizedDirection.Normalize();
	const DirectX::SimpleMath::Ray ray(origin, normalizedDirection);

	float nearestDistance = std::numeric_limits<float>::max();
	int nearestIndex = -1;
	EditorObjectType nearestType = EditorObjectType::None;

	if (worldWater.enabled)
	{
		const DirectX::BoundingBox localBounds({0.0f, 0.0f, 0.0f}, {0.5f, 0.1f, 0.5f});
		DirectX::BoundingBox waterBounds;
		localBounds.Transform(waterBounds, worldWater.transform.GetMatrix());

		float distance = 0.0f;
		if (ray.Intersects(waterBounds, distance))
		{
			nearestDistance = distance;
			nearestIndex = 0;
			nearestType = EditorObjectType::WorldWater;
		}
	}

	for (int index = 0; index < Count(blockedAreas); ++index)
	{
		const DirectX::BoundingBox localBounds(Vector3::Zero, Vector3(0.5f, 0.5f, 0.5f));
		DirectX::BoundingBox worldBounds;
		localBounds.Transform(worldBounds, blockedAreas[index].transform.GetMatrix());

		float distance = 0.0f;
		if (ray.Intersects(worldBounds, distance) && distance < nearestDistance)
		{
			nearestDistance = distance;
			nearestIndex = index;
			nearestType = EditorObjectType::BlockedArea;
		}
	}

	Vector3 surfaceNormal;
	const int propIndex = RaycastEditorProps(origin, normalizedDirection, nearestDistance, surfaceNormal);
	if (propIndex >= 0)
	{
		nearestIndex = propIndex;
		nearestType = EditorObjectType::Prop;
	}

	return SelectEditorObject(nearestType, nearestIndex);
}

int StageLoader::RaycastEditorProps(
	const Vector3& origin, const Vector3& direction, float& nearestDistance, Vector3& normal, int ignoredPropIndex)
{
	if (direction.LengthSquared() < 0.000001f) return -1;

	Vector3 normalizedDirection = direction;
	normalizedDirection.Normalize();
	const DirectX::SimpleMath::Ray ray(origin, normalizedDirection);

	int nearestIndex = -1;

	for (int index = 0; index < Count(propDataList); ++index)
	{
		if (index == ignoredPropIndex) continue;

		PropData& propData = propDataList[index];
		DirectX::BoundingBox worldBounds;
		if (!GetPropWorldBounds(propData, worldBounds)) continue;

		// 先に箱で絞ってから面を調べる
		float boundsDistance = 0.0f;
		if (!ray.Intersects(worldBounds, boundsDistance) || boundsDistance >= nearestDistance) continue;

		const Matrix modelTransform = MakeRootOffset(*propData.model) * propData.transform.GetMatrix();
		if (RaycastModel(*propData.model, modelTransform, ray, nearestDistance, normal)) nearestIndex = index;
	}

	return nearestIndex;
}

void StageLoader::ClearEditorSelection()
{
	selectedEditorObjectType = EditorObjectType::None;
	selectedEditorObjectIndex = -1;
}

Transform* StageLoader::GetSelectedEditorTransform()
{
	const int index = selectedEditorObjectIndex;

	switch (selectedEditorObjectType)
	{
	case EditorObjectType::WorldWater:
		return &worldWater.transform;

	case EditorObjectType::PlayerStart:
		if (IsValidIndex(index, playerStartTransforms)) return &playerStartTransforms[index];
		break;

	case EditorObjectType::BlockedArea:
		if (IsValidIndex(index, blockedAreas)) return &blockedAreas[index].transform;
		break;

	case EditorObjectType::Prop:
		if (IsValidIndex(index, propDataList))
		{
			PropData& propData = propDataList[index];
			if (!propData.model) propData.model = LoadPropModel(propData.modelPath);
			if (!propData.model) return nullptr;

			// 操作の中心はPLACEMENTの位置にする
			selectedEditorTransform = propData.transform;
			selectedEditorTransform.position =
				Vector3::Transform(GetPropPlacementOffset(*propData.model), propData.transform.GetMatrix());
			return &selectedEditorTransform;
		}
		break;

	case EditorObjectType::Effect:
		if (IsValidIndex(index, effects)) return &effects[index].transform;
		break;

	default:
		break;
	}

	ClearEditorSelection();

	return nullptr;
}

void StageLoader::RefreshSelectedEditorObject()
{
	const int index = selectedEditorObjectIndex;

	switch (selectedEditorObjectType)
	{
	case EditorObjectType::WorldWater:
		ApplyWorldWaterData();
		break;

	case EditorObjectType::BlockedArea:
		ApplyBlockedAreaData(index);
		break;

	case EditorObjectType::Effect:
		if (IsValidIndex(index, effects)) UpdateEffect(effects[index]);
		break;

	case EditorObjectType::Prop:
		if (IsValidIndex(index, propDataList) && IsValidIndex(index, addedPropActors) && addedPropActors[index])
		{
			// PLACEMENTの位置からモデルの原点に戻す
			PropData& propData = propDataList[index];
			propData.transform.scale = selectedEditorTransform.scale;
			propData.transform.rotation = selectedEditorTransform.rotation;
			BuildEditorPropTransform(*propData.model, selectedEditorTransform.position, propData.transform);
			ApplyPropData(addedPropActors[index], propData);
		}
		break;

	default:
		break;
	}
}

// エディタの表示

void StageLoader::DrawEditorGUI()
{
	if (ImGui::Button(ICON_FA_COG " 侵入不可エリアを追加")) AddEditorBlockedArea();

	DrawEditorHierarchy();
	ImGui::Separator();
	DrawSelectedEditorInspector();
}

bool StageLoader::DrawEditorHierarchy()
{
	bool changed = false;
	constexpr ImGuiTreeNodeFlags groupFlags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth;

	const auto item = [&](EditorObjectType type, int index, const std::string& label) {
		ImGui::PushID(static_cast<int>(type));
		ImGui::PushID(index);

		if (ImGui::Selectable(label.c_str(), selectedEditorObjectType == type && selectedEditorObjectIndex == index))
		{
			SelectEditorObject(type, index);
			changed = true;
		}

		ImGui::PopID();
		ImGui::PopID();
	};

	const std::string effectLabel = ICON_FA_MAGIC " エフェクト (" + std::to_string(effects.size()) + ")###Effects";
	if (ImGui::TreeNodeEx(effectLabel.c_str(), groupFlags))
	{
		for (int index = 0; index < Count(effects); ++index)
			item(EditorObjectType::Effect, index,
				ICON_FA_MAGIC " " + effects[index].effectName + " " + std::to_string(index + 1));

		ImGui::TreePop();
	}

	item(EditorObjectType::WorldWater, 0, ICON_FA_WATER " ワールド水面");

	for (int index = 0; index < Count(playerStartTransforms); ++index)
		item(EditorObjectType::PlayerStart, index,
			ICON_FA_MAP_MARKER_ALT " プレイヤー初期位置 " + std::to_string(index + 1));

	for (int index = 0; index < Count(blockedAreas); ++index)
		item(EditorObjectType::BlockedArea, index, ICON_FA_COG " " + blockedAreas[index].name);

	// 配置物はモデルごとにまとめる
	std::map<std::string, std::vector<int>> groups;
	for (int index = 0; index < Count(propDataList); ++index)
		groups[propDataList[index].modelPath].push_back(index);

	for (const auto& [modelPath, indices] : groups)
	{
		const std::string name = GetModelName(modelPath);
		const std::string label = ICON_FA_CUBE " " + name + " (" + std::to_string(indices.size()) + ")###" + modelPath;
		if (!ImGui::TreeNodeEx(label.c_str(), groupFlags)) continue;

		for (int index : indices)
		{
			const std::string& tag = propDataList[index].spawnTag;
			item(EditorObjectType::Prop, index,
				name + " " + std::to_string(index + 1) + (tag.empty() ? "" : " [" + tag + "]"));
		}

		ImGui::TreePop();
	}

	return changed;
}

void StageLoader::DrawSelectedEditorInspector()
{
	const int index = selectedEditorObjectIndex;

	switch (selectedEditorObjectType)
	{
	case EditorObjectType::None:
		ImGui::TextDisabled("配置物を選択してください");
		break;

	case EditorObjectType::WorldWater:
		DrawWorldWaterEditor();
		break;

	case EditorObjectType::PlayerStart:
		if (IsValidIndex(index, playerStartTransforms)) DrawPlayerStartEditor(index);
		break;

	case EditorObjectType::BlockedArea:
		if (IsValidIndex(index, blockedAreas)) DrawBlockedAreaEditor(index);
		break;

	case EditorObjectType::Prop:
		if (IsValidIndex(index, propDataList))
		{
			ImGui::SetNextItemOpen(true, ImGuiCond_Once);
			DrawPropEditor(index);
		}
		break;

	case EditorObjectType::Effect:
		if (IsValidIndex(index, effects)) DrawEffectEditor(index);
		break;
	}
}

void StageLoader::DrawPropEditor(int index)
{
	PropData& propData = propDataList[index];
	const std::string name = GetModelName(propData.modelPath);
	const std::string label = ICON_FA_CUBE " " + name + " - [ " + propData.spawnTag + " ]###Prop";

	ImGui::PushID(index);
	if (!ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_Selected))
	{
		ImGui::PopID();
		return;
	}

	propData.transform.DrawGUI();

	if (ImGui::InputText(ICON_FA_TAG " SpawnTag", &propData.spawnTag) && IsValidIndex(index, addedPropActors) &&
		addedPropActors[index] && stage->Get_actorManager().Contains(addedPropActors[index]))
	{
		ConfigureSpawner(addedPropActors[index], propData);
	}

	ImGui::Text("生成対象: %s", name.c_str());

	const bool remove = ImGui::Button(ICON_FA_TRASH " 削除");
	ImGui::SameLine();
	const bool duplicate = ImGui::Button(ICON_FA_COPY " 複製");

	ImGui::TreePop();
	ImGui::PopID();

	if (remove)
	{
		DeleteSelectedEditorObject();
	}
	else if (duplicate)
	{
		PropData copy = propData;
		copy.initialSpawned = false;
		if (copy.model) copy.model = copy.model->CloneRuntimeInstance(true);

		propDataList.insert(propDataList.begin() + index + 1, std::move(copy));
		Actor* actor = CreatePropActor(propDataList[index + 1]);
		addedPropActors.insert(addedPropActors.begin() + index + 1, actor);
		SelectEditorObject(EditorObjectType::Prop, index + 1);
	}
}

void StageLoader::DrawPlayerStartEditor(int index)
{
	Transform& playerStart = playerStartTransforms[index];
	const std::string label =
		ICON_FA_MAP_MARKER_ALT " プレイヤー初期位置 " + std::to_string(index + 1) + "###PlayerStart";

	ImGui::PushID(index);
	ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(125, 82, 8, 255));
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(170, 112, 12, 255));

	const bool open = ImGui::TreeNodeEx(label.c_str(),
		ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_Selected);
	if (ImGui::IsItemClicked()) SelectEditorObject(EditorObjectType::PlayerStart, index);

	bool duplicate = false;
	bool remove = false;
	if (ImGui::BeginPopupContextItem("PlayerStartContext"))
	{
		duplicate = ImGui::MenuItem("複製");
		remove = ImGui::MenuItem("削除");
		ImGui::EndPopup();
	}

	ImGui::PopStyleColor(2);

	if (open)
	{
		playerStart.DrawGUI(true);
		remove |= ImGui::Button(ICON_FA_TRASH " 削除");
		ImGui::SameLine();
		duplicate |= ImGui::Button(ICON_FA_COPY " 複製");
		ImGui::TreePop();
	}

	ImGui::PopID();

	if (duplicate)
	{
		playerStartTransforms.push_back(playerStart);
		SelectEditorObject(EditorObjectType::PlayerStart, Count(playerStartTransforms) - 1);
	}
	else if (remove)
	{
		DeleteSelectedEditorObject();
	}
}

void StageLoader::DrawBlockedAreaEditor(int index)
{
	BlockedAreaData& area = blockedAreas[index];
	const std::string label = area.name + "###BlockedArea";

	ImGui::PushID(index);
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);

	const bool open =
		ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_Selected);
	if (ImGui::IsItemClicked()) SelectEditorObject(EditorObjectType::BlockedArea, index);
	if (!open)
	{
		ImGui::PopID();
		return;
	}

	ImGui::InputText(ICON_FA_COG " 名前", &area.name);
	area.transform.DrawGUI();
	ApplyBlockedAreaData(index);

	const bool remove = ImGui::Button(ICON_FA_TRASH " 削除");
	ImGui::SameLine();
	const bool duplicate = ImGui::Button(ICON_FA_COPY " 複製");

	ImGui::TreePop();
	ImGui::PopID();

	if (remove)
	{
		DeleteSelectedEditorObject();
	}
	else if (duplicate)
	{
		BlockedAreaData copy = area;
		copy.name += " Copy";

		blockedAreas.insert(blockedAreas.begin() + index + 1, std::move(copy));
		Actor* actor = CreateBlockedAreaActor(blockedAreas[index + 1]);
		blockedAreaActors.insert(blockedAreaActors.begin() + index + 1, actor);
		SelectEditorObject(EditorObjectType::BlockedArea, index + 1);
	}
}

void StageLoader::DrawWorldWaterEditor()
{
	ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(8, 82, 125, 255));
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(12, 118, 170, 255));

	const bool open = ImGui::TreeNodeEx(ICON_FA_WATER " ワールド水面###WorldWater",
		ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_Selected);
	if (ImGui::IsItemClicked()) SelectEditorObject(EditorObjectType::WorldWater, 0);

	ImGui::PopStyleColor(2);

	if (!open) return;

	Transform& transform = worldWater.transform;
	WaterRenderer::Settings& settings = worldWater.settings;

	bool changed = ImGui::Checkbox(ICON_FA_COG " 有効##WorldWater", &worldWater.enabled);
	changed |= ImGui::DragFloat(ICON_FA_COG " 水位", &transform.position.y, 0.05f, -500.0f, 500.0f);
	changed |= ImGuiToolKit::DragSizeFloat("横幅", &transform.scale.x, 1.0f, 1.0f, 10000.0f);
	changed |= ImGuiToolKit::DragSizeFloat("奥行き", &transform.scale.z, 1.0f, 1.0f, 10000.0f);

	ImGui::SeparatorText("水面表現");
	changed |= ImGuiToolKit::ColorEdit4("浅瀬の色", &settings.shallowColor.x);
	changed |= ImGuiToolKit::ColorEdit4("深い色", &settings.deepColor.x);
	changed |= ImGui::DragFloat(ICON_FA_COG " 波の細かさ", &settings.waveScale, 0.01f, 0.01f, 10.0f);
	changed |= ImGuiToolKit::DragSpeedFloat("波の速度", &settings.waveSpeed, 0.01f, -5.0f, 5.0f);
	changed |= ImGui::DragFloat(ICON_FA_COG " 波の強さ", &settings.waveStrength, 0.005f, 0.0f, 2.0f);
	changed |= ImGui::DragFloat(ICON_FA_COG " フレネル範囲", &settings.fresnelPower, 0.05f, 0.1f, 12.0f);
	changed |= ImGui::DragFloat(ICON_FA_COG " 縁の明るさ", &settings.fresnelStrength, 0.01f, 0.0f, 3.0f);
	changed |= ImGui::SliderFloat(ICON_FA_COG " 水面の濃さ", &settings.opacity, 0.0f, 1.0f);
	changed |= ImGui::DragFloat(ICON_FA_COG " 岸際のぼかし", &settings.shoreFadeDistance, 0.01f, 0.01f, 5.0f);

	if (changed) ApplyWorldWaterData();

	ImGui::TreePop();
}

void StageLoader::DrawEffectEditor(int index)
{
	EffectData& value = effects[index];

	if (ImGui::BeginCombo("エフェクト", value.effectName.c_str()))
	{
		for (const auto& candidate : EffectManager::GetEffectPaths())
		{
			if (!ImGui::Selectable(candidate.c_str(), candidate == value.effectName)) continue;

			StopEffect(value);
			value.effect.reset();
			value.effectName = candidate;
			value.handle = -1;
			value.started = false;
		}

		ImGui::EndCombo();
	}

	value.transform.DrawGUI();
	ImGui::Checkbox("ループ再生", &value.loop);

	if (ImGui::Button("再生"))
	{
		StopEffect(value);
		value.started = false;
	}

	ImGui::SameLine();
	if (ImGui::Button("削除"))
	{
		DeleteSelectedEditorObject();
		return;
	}

	UpdateEffect(value);
}

void StageLoader::DrawSpawnTags(const Vector2& viewportMin, const Vector2& viewportMax)
{
	Camera* camera = stage->GetActiveCamera();
	if (!camera) return;

	const Matrix viewProjection = camera->GetView() * camera->Get_projection();
	const ImVec2 screenOrigin = ImGui::GetMainViewport()->Pos;
	const Vector2 viewportSize(Game::Graphics::ScreenWidth, Game::Graphics::ScreenHeight);
	ImDrawList* drawList = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
	drawList->PushClipRect({viewportMin.x, viewportMin.y}, {viewportMax.x, viewportMax.y}, true);

	for (PropData& prop : propDataList)
	{
		if (prop.spawnTag.empty()) continue;

		DirectX::BoundingBox bounds;
		if (!GetPropWorldBounds(prop, bounds)) continue;

		const Vector3 anchor(bounds.Center.x, bounds.Center.y + bounds.Extents.y, bounds.Center.z);
		Vector2 screenPosition;
		if (!WorldToScreen(anchor, viewProjection, viewportSize, screenPosition)) continue;

		const ImVec2 textSize = ImGui::CalcTextSize(prop.spawnTag.c_str());
		const ImVec2 position(screenOrigin.x + screenPosition.x - textSize.x * 0.5f,
			screenOrigin.y + screenPosition.y - textSize.y - 12.0f);

		drawList->AddRectFilled({position.x - 5.0f, position.y - 3.0f},
			{position.x + textSize.x + 5.0f, position.y + textSize.y + 3.0f}, IM_COL32(0, 0, 0, 170), 4.0f);
		drawList->AddText(position, IM_COL32(255, 255, 255, 255), prop.spawnTag.c_str());
	}

	constexpr ImU32 effectColor = IM_COL32(100, 220, 255, 255);

	for (const EffectData& value : effects)
	{
		Vector2 screenPosition;
		if (!WorldToScreen(value.transform.position, viewProjection, viewportSize, screenPosition)) continue;

		const ImVec2 position(screenOrigin.x + screenPosition.x, screenOrigin.y + screenPosition.y);
		drawList->AddCircle(position, 10.0f, effectColor, 16, 2.0f);
		drawList->AddText({position.x + 14.0f, position.y - 7.0f}, effectColor, value.effectName.c_str());
	}

	drawList->PopClipRect();
}
