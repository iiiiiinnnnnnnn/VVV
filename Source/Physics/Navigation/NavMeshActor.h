#pragma once
#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "Core/Object/Object.h"
#include "Rendering/Component/Terrain.h"

class Terrain;
struct RenderContext;

class NavMeshActor : public Component
{
public:
	void OnAwake() override;
	NavMeshActor(Object* owner);
	~NavMeshActor() override;

	void Update() override;
	void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_MAP " ナビメッシュ生成"; }

	bool FindNextPoint(const Vector3& start, const Vector3& goal, Vector3& nextPoint,
		Vector3* reachableGoal = nullptr, float goalSearchDistance = 0.0f);

	bool FindNearestPoint(const Vector3& position, Vector3& nearestPoint) const;

	bool IsOutsideOrNearBoundary(const Vector3& position, float distance) const;

	bool FindRecoveryPoint(
		const Vector3& position, float safeDistance, Vector3& recoveryPoint) const;

	bool FindRandomPoint(
		const Vector3& center, float minDistance, float maxDistance, Vector3& randomPoint) const;

	bool MoveAlongSurface(const Vector3& start, const Vector3& end, Vector3& resultPosition) const;

	bool IsCliffAlongSegment(const Vector3& start, const Vector3& goal, float maxSlope) const;

	void RequestBuild(int delayFrames = 1);
	void RequestBuildRegion(const Vector3& center, float radius, int delayFrames = 1);
	std::string SaveSettingsJson() const;
	bool LoadSettingsJson(const std::string& text);

	GETTER_STATIC(active)

private:
	struct DebugCell
	{
		Vector3 corners[3] = {};
		bool walkable = false;
	};

	// 動的地形用NavMeshタイル

	static constexpr int CellsPerTile = 32;

	struct NavTile
	{
		dtTileRef reference = 0;
	};

	void Build();
	bool BuildTile(int tileX, int tileZ, Terrain& terrain);
	void RebuildRegion();
	void RefreshDebugCells();
	void Release();
	Vector3 ProjectTerrainPosition(const Vector3& position, bool navigationBase) const;

	static NavMeshActor* active;

	dtNavMesh* navMesh = nullptr;
	dtNavMeshQuery* navQuery = nullptr;

	bool buildRequested = true;
	bool regionBuildRequested = false;
	bool built = false;
	int buildDelayFrames = 1;
	int tileCountX = 0;
	int tileCountZ = 0;
	bool simplifyFlatAreas = true;
	float simplifyHeightError = 0.02f;
	int simplifyMaxCells = 8;
	static constexpr float nearestPolyExtent = 8.0f;
	float agentHeight = 2.0f;
	float agentRadius = 0.4f;
	float agentMaxClimb = 0.3f;
	float agentMaxSlope = 45.0f;
	float contourMaxError = 1.3f;
	float navMinY = -100.0f;
	float navMaxY = 100.0f;
	std::string statusMessage;
	std::vector<DebugCell> debugCells;
	std::vector<NavTile> navTiles;
	float buildMinY = -100.0f;
	float buildMaxY = 100.0f;
	Vector3 rebuildRegionMin = Vector3::Zero;
	Vector3 rebuildRegionMax = Vector3::Zero;
	static constexpr int maxPathPoints = 256;
	float points[maxPathPoints * 3] = {};
	int pointCount = 0;

	// インスペクタ
	ImGui::bynder_custom inputText{this, "入力", [this] {
		if (const Terrain* terrain = owner ? owner->GetComponent<Terrain>() : nullptr)
			ImGui::Text("入力：NavMesh範囲マップ %d × %d",
				terrain->Get_TerrainTextureWidth(), terrain->Get_TerrainTextureHeight());
	}};
	// キャラクターの通行条件はRecastの生成設定に統一する
	ImGui::bynder_view<float> heightView{this, "エージェントの高さ", agentHeight, true, ImGui::FlagType::standard, {.speed = 0.05f, .min = 0.1f, .max = 20.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> radiusView{this, "エージェントの半径", agentRadius, true, ImGui::FlagType::standard, {.speed = 0.05f, .min = 0.0f, .max = 10.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> climbView{this, "登れる段差", agentMaxClimb, true, ImGui::FlagType::standard, {.speed = 0.05f, .min = 0.0f, .max = 20.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> slopeView{this, "歩行可能な最大傾斜", agentMaxSlope, true, ImGui::FlagType::degrees, {.speed = 0.5f, .min = 0.0f, .max = 89.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> minYView{this, "生成する高さの下限", navMinY, true, ImGui::FlagType::standard, {.speed = 1.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> maxYView{this, "生成する高さの上限", navMaxY, true, ImGui::FlagType::standard, {.speed = 1.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<bool> simplifyView{this, "平面のポリゴンを削減", simplifyFlatAreas, true, ImGui::FlagType::onoff, {}, [this] { RequestBuild(); }};
	ImGui::bynder_view<float> simplifyErrorView{this, "詳細メッシュの高さ誤差", simplifyHeightError, true, ImGui::FlagType::standard, {.speed = 0.001f, .min = 0.0f, .max = 1.0f}, [this] { RequestBuild(); }};
	ImGui::bynder_view<int> simplifyCellsView{this, "輪郭辺の最大長（セル）", simplifyMaxCells, true, ImGui::FlagType::standard, {.min = 1, .max = CellsPerTile}, [this] { RequestBuild(); }};
	ImGui::bynder_text polygonText{this, "生成ポリゴン数", [this] {
		int count = 0;
		if (navMesh)
		{
			const dtNavMesh& mesh = *navMesh;
			for (int i = 0; i < mesh.getMaxTiles(); ++i)
			{
				const dtMeshTile* tile = mesh.getTile(i);
				if (tile && tile->header) count += tile->header->polyCount;
			}
		}
		return std::to_string(count);
	}};
	ImGui::bynder_text statusText{this, "状態", [this] { return statusMessage; }};
	ImGui::bynder_button rebuildButton{this, "ナビメッシュを再生成", [this] { RequestBuild(); }};
};
