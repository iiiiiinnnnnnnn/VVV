#pragma once

#include "Physics/Core/CollidersDef.h"

#include "PhysicsMaterialViews.h"
#include "Core/Object/Object.h"
#include "Rendering/Component/Terrain.h"

class TerrainMeshCollider : public PhysicsComponent
{
public:
    struct CollisionArea
    {
        float minX = 0.0f, maxX = 1.0f, minZ = 0.0f, maxZ = 1.0f;
    };

    TerrainMeshCollider(
        Object* owner,
        LayerId layerId,
        Rigidbody* rigidbody,
        const CollisionArea& collisionArea = {},
        PxMaterial* material = nullptr,
        bool rebuildOnAwake = true);
    ~TerrainMeshCollider() override;

    void OnAwake() override;
    void Render(const RenderContext& rc) override;
    const char* GetDebugName() const override { return ICON_FA_SHAPES " 地形メッシュコライダー"; }

    void RebuildFromTerrain(bool saveCache = true);
    void RebuildRegionFromTerrain(float minX, float maxX, float minZ, float maxZ);
    bool NeedsGpuRebuild() const { return pendingGpuRebuild; }
    void RequestGpuRebuild() { pendingGpuRebuild = true; }

    struct TerrainColliderVxHeader
    {
        char magic[4] = {'V', 'V', 'V', 'X'};
        uint32_t version = 3;
        uint32_t vertexCount = 0;
        uint32_t indexCount = 0;
        uint64_t terrainDataHash = 0;
        float minX = 0.0f;
        float maxX = 1.0f;
        float minZ = 0.0f;
        float maxZ = 1.0f;
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        float scaleZ = 1.0f;
        float terrainSize = 500.0f;
        int gridResolution = 0;
        float edgeFactor = 0.0f;
        float innerFactor = 0.0f;
        float heightScaler = 0.0f;
    };

private:
    // 動的地形コライダーのチャンク分割

    static constexpr int ChunkCountPerAxis = 8;

    struct ColliderChunk
    {
        CollisionArea area;
        PxShape* shape = nullptr;
        std::vector<Vector3> vertices;
        std::vector<uint32_t> indices;
    };

    void InitializeChunks();
    void BuildChunksFromCachedMesh(
        const std::vector<Vector3>& vertices,
        const std::vector<uint32_t>& indices);
    void RebuildChunk(ColliderChunk& chunk);
    void RefreshDebugMesh();

    bool LoadCachedMesh(std::vector<Vector3>& vertices, std::vector<uint32_t>& indices);
    bool SaveCachedMesh(const std::vector<Vector3>& vertices, const std::vector<uint32_t>& indices);
    void ApplyOwnerScale(std::vector<Vector3>& vertices) const;
    void UpdateShape(
        PxShape*& shape,
        const std::vector<Vector3>& vertices,
        const std::vector<uint32_t>& indices);
    void ReleaseShape(PxShape*& shape);
    void ClampCollisionArea();

    Rigidbody* rigidbody = nullptr;
    PxMaterial* material = nullptr;

    CollisionArea collisionArea;

    std::vector<Vector3> debugVertices;
    std::vector<uint32_t> debugIndices;
    std::vector<ColliderChunk> chunks;
    std::string vxMessage;
    bool pendingGpuRebuild = false;
    bool rebuildOnAwake = true;

    // インスペクタ
    void LoadColliderFromCache();

    ImGui::bynder_view<float> minXView{this, "Collision Area AABB/Min X", collisionArea.minX, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f},
        [this] { ClampCollisionArea(); }};
    ImGui::bynder_view<float> maxXView{this, "Collision Area AABB/Max X", collisionArea.maxX, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f},
        [this] { ClampCollisionArea(); }};
    ImGui::bynder_view<float> minZView{this, "Collision Area AABB/Min Z", collisionArea.minZ, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f},
        [this] { ClampCollisionArea(); }};
    ImGui::bynder_view<float> maxZView{this, "Collision Area AABB/Max Z", collisionArea.maxZ, true, ImGui::FlagType::standard, {.speed = 0.01f, .min = 0.0f, .max = 1.0f},
        [this] { ClampCollisionArea(); }};
    ImGui::bynder_button resetAreaButton{this, "Collision Area AABB/Reset Full Terrain Area",
        [this] { collisionArea = {}; }};
    ImGui::bynder_button remakeButton{this, "Remake Terrain .vx Collider", [this] { RequestGpuRebuild(); }};
    ImGui::bynder_button loadButton{this, "Load Terrain .vx Collider", [this] { LoadColliderFromCache(); }};
    ImGui::bynder_button saveButton{this, "Save Current Terrain .vx Collider",
        [this] { SaveCachedMesh(debugVertices, debugIndices); }};
    ImGui::bynder_custom terrainInfo{this, "地形", [this] {
        const Terrain* terrain = owner->GetComponent<Terrain>();
        if (!terrain) return;
        ImGui::Text("HeightMap: %d x %d", terrain->Get_TerrainTextureWidth(), terrain->Get_TerrainTextureHeight());
        ImGui::Text("VX: %s", terrain->GetColliderVertexPath().generic_string().c_str());
    }};
    ImGui::bynder_text messageText{this, "状態", [this] { return vxMessage; }};
    ImGui::bynder_text verticesText{this, "Vertices", [this] { return std::format("{}", debugVertices.size()); }};
    ImGui::bynder_text trianglesText{this, "Triangles", [this] { return std::format("{}", debugIndices.size() / 3); }};
    PhysicsMaterialViews materialViews{this, material};
};
