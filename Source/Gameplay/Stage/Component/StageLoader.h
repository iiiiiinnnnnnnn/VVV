#pragma once

#include "Core/Foundation/Property.h"
#include "Resource/VMDLModel.h"
#include "Core/Object/Component.h"
#include "Gameplay/Actor/Actor.h"
#include "Rendering/Renderer/WaterRenderer.h"
#include "IconsFontAwesome5.h"

class Effect;
class Spawner;
class Stage;
class Water;

class StageLoader : public Component
{
public:
	enum class EditorObjectType
	{
		None,
		WorldWater,
		PlayerStart,
		BlockedArea,
		Prop,
		Effect
	};

	struct EditorObjectReference
	{
		EditorObjectType type = EditorObjectType::None;
		int index = -1;
		Transform* transform = nullptr;
	};

	using SpawnerFactory =
		std::function<std::shared_ptr<Actor>(const Transform&, const std::string&, const std::string&)>;

	// 生成と更新
	StageLoader(Object* owner, Stage* stage, std::filesystem::path jsonPath);
	StageLoader(Object* owner, Stage* stage, const std::string& jsonText, bool fromMemory);
	~StageLoader() override;

	void OnAwake() override;
	void Update() override;

	const char* GetDebugName() const override
	{
		return ICON_FA_BOX " ステージ読み込み";
	}

	// 読み込みと保存
	void LoadJson();
	void LoadJsonText(const std::string& text);
	void SaveJson();
	std::string SaveJsonText();
	GETTER(error)

	// ゲームから使う情報
	GETTER_NAMED(worldWater.transform.position.y, worldWaterHeight)
	GETTER(playerStartTransforms)
	bool HasPlayerStart() const
	{
		return !playerStartTransforms.empty();
	}
	const Transform& GetRandomPlayerStartTransform() const;
	void RegisterSpawnerFactory(const std::string& entityName, SpawnerFactory factory);
	std::vector<Spawner*> GetSpawners(std::string_view entityName = {}) const;

	// エディタでの追加と削除
	void SetEditorModels(const std::unordered_map<std::string, std::shared_ptr<VMDLModel>>* models)
	{
		editorModels = models;
		editorSelectionBounds.clear();
	}
	bool AddEditorProp(
		const std::string& modelPath, const Vector3& terrainPoint, const Quaternion& rotation = Quaternion::Identity);
	bool BuildEditorPropTransform(VMDLModel& model, const Vector3& placementPoint, Transform& transform);
	void SetEditorPlayerStart(const Vector3& terrainPoint);
	void AddEditorBlockedArea();
	void AddEditorEffect(const std::string& effectName, const Vector3& position);
	std::vector<std::string> GetMissingModelPaths() const;
	bool ReplaceMissingModelPath(const std::string& missingPath, const std::string& replacementPath);
	void RemovePropsWithModelPath(const std::string& modelPath);

	// エディタでの選択
	std::vector<EditorObjectReference> GetEditorObjects();
	bool SelectEditorObject(EditorObjectType type, int index);
	bool SelectEditorActor(const Actor* actor);
	bool SelectEditorObjectAtRay(const Vector3& origin, const Vector3& direction);
	int RaycastEditorProps(const Vector3& origin, const Vector3& direction, float& nearestDistance, Vector3& normal,
		int ignoredPropIndex = -1);
	void ClearEditorSelection();
	bool DeleteSelectedEditorObject();
	Transform* GetSelectedEditorTransform();
	void RefreshSelectedEditorObject();
	GETTER(selectedEditorObjectType)
	GETTER(selectedEditorObjectIndex)

	// エディタの表示
	bool DrawEditorHierarchy();
	void DrawSelectedEditorInspector();
	void DrawSpawnTags(const Vector2& viewportMin, const Vector2& viewportMax);

private:
	struct PropData
	{
		Transform transform;
		std::string modelPath;
		std::string spawnTag;
		bool initialSpawned = false;

		std::shared_ptr<VMDLModel> model;
		bool editorPreview = false;
	};

	struct WorldWaterData
	{
		bool enabled = false;
		Transform transform;
		WaterRenderer::Settings settings;

		WorldWaterData()
		{
			transform.scale = {1000.0f, 1.0f, 1000.0f};
		}
	};

	struct BlockedAreaData
	{
		std::string name = "Blocked Area";
		Transform transform;
	};

	struct EffectData
	{
		Transform transform;
		std::string effectName;
		bool loop = true;
		std::shared_ptr<Effect> effect;
		int handle = -1;
		bool started = false;
	};

	// 読み込み
	void ClearStage();
	void LoadWorldWater(const json& root);
	void LoadPlayerStarts(const json& root);
	void LoadBlockedAreas(const json& root);
	void LoadProps(const json& root);
	void LoadEffects(const json& root);

	// 配置物
	std::shared_ptr<VMDLModel> LoadPropModel(const std::string& modelPath) const;
	bool ValidateModelName(const std::string& modelPath, const std::string& replacedPath = {});
	Actor* CreatePropActor(PropData& propData);
	void ApplyPropData(Actor* actor, PropData& propData);
	void ConfigureSpawner(Actor* actor, const PropData& propData);
	void DestroyPropActor(Actor* actor);
	Vector3 GetPropPlacementOffset(VMDLModel& model);
	bool GetPropWorldBounds(PropData& propData, DirectX::BoundingBox& worldBounds);

	// 侵入不可エリア、水面、エフェクト
	Actor* CreateBlockedAreaActor(BlockedAreaData& area);
	void ApplyBlockedAreaData(int index);
	void CreateWorldWaterActor();
	void DestroyWorldWaterActor();
	void ApplyWorldWaterData();
	void UpdateEffect(EffectData& value);
	void StopEffect(EffectData& value);
	void StopEffects();

	// エディタの表示
	void DrawEditorGUI();
	void DrawPropEditor(int index);
	void DrawPlayerStartEditor(int index);
	void DrawBlockedAreaEditor(int index);
	void DrawWorldWaterEditor();
	void DrawEffectEditor(int index);

	ImGui::bynder_custom editorView{this, "エディタ", [this] { DrawEditorGUI(); }};

	// 読み込み元
	Stage* stage = nullptr;
	std::filesystem::path jsonPath;
	std::string jsonText;
	std::string error;

	// 配置データ
	std::vector<PropData> propDataList;
	std::vector<Transform> playerStartTransforms;
	std::vector<BlockedAreaData> blockedAreas;
	std::vector<EffectData> effects;
	WorldWaterData worldWater;

	// 生成したアクター(propDataList、blockedAreasと同じ並び)
	std::vector<Actor*> addedPropActors;
	std::vector<Actor*> blockedAreaActors;
	Water* worldWaterActor = nullptr;
	std::unordered_map<std::string, SpawnerFactory> spawnerFactories;

	// エディタ
	const std::unordered_map<std::string, std::shared_ptr<VMDLModel>>* editorModels = nullptr;
	std::unordered_map<std::string, DirectX::BoundingBox> editorSelectionBounds;
	EditorObjectType selectedEditorObjectType = EditorObjectType::None;
	int selectedEditorObjectIndex = -1;
	Transform selectedEditorTransform;
};
