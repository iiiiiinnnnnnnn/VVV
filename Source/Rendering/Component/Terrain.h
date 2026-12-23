#pragma once

#include "Core/Foundation/Property.h"


#include <DirectXTex.h>

#include "Application/Time/Clock.h"
#include "Core/Object/Transform.h"
#include "Core/Object/Component.h"
#include "TerrainGrassRenderer.h"
#include "Rendering/Core/RenderContext.h"
#include "Application/SettingsAndDebug/PhysicsLayerManager.h"

class Effect;
class Texture;

struct TerrainDecal
{
	Transform transform;
	std::string texturePath;
	std::shared_ptr<Texture> texture;
	float opacity = 1.0f;
};

class Terrain : public Component
{
public:
	void OnAwake() override;
	// 基本処理

	Terrain(Object* owner);
	~Terrain() override = default;

	void Update() override;
	void Render(const RenderContext& rc) override;
	const char* GetDebugName() const override { return ICON_FA_MOUNTAIN " テライン地形"; }

	// 描画

	void RenderShadowMap(
		ID3D11DeviceContext* dc,
		const Matrix& lightViewProjection);
	void ApplyDistanceFogSettings(RenderSettings& settings) const;
	void PrepareRenderResources();

	// 地形変形

	float GetHeightByUV(float u, float v) const;
	float GetHeightByWorldPos(const Vector3& worldPosition) const;
	float GetSurfaceHeightByUV(float u, float v, bool navigationBase = false) const;
	float GetNavigationHeightByUV(float u, float v) const;
	void GetNavigationHeightRange(float& minHeight, float& maxHeight) const;
	float GetNavMeshMaskByUV(float u, float v) const;
	void SetNavMeshMaskByUV(float u, float v, float value);
	bool HasNavMeshMask() const { return navMeshMaskInitialized; }
	Vector3 GetSurfaceNormalByUV(float u, float v, bool navigationBase = false) const;
	float GetGrassMaskByUV(float u, float v) const;
	int GetSurfaceLayerIndex(const Vector3& worldPosition) const;
	int GetSurfaceLayerIndexByUV(float u, float v) const;
	std::string GetSurfaceLayerName(const Vector3& worldPosition) const;
	int GetTerrainLayerCount() const { return static_cast<int>(terrainLayers.size()); }
	const std::string& GetTerrainLayerName(int index) const { return terrainLayers.at(index).name; }
	void Deform(const Vector3& worldPosition, const Vector3& direction, float power,
		float radius = 0.0f);
	bool RemoveGrassInSphere(const Vector3& worldCenter, float worldRadius, LayerId sourceLayer);

	// 地形設定

	GETTER(terrainSize)
	void SetTerrainSize(float value);

	GETTER(gridResolution)
	void SetGridResolution(int value);

	GETTER_NAMED(tesselation_constant.edge_factor, tessellationEdgeFactor)
	void SetTessellationEdgeFactor(float value);

	GETTER_NAMED(tesselation_constant.inner_factor, tessellationInnerFactor)
	void SetTessellationInnerFactor(float value);

	GETTER_NAMED(tesselation_constant.height_scaler, heightScaler)
	void SetHeightScaler(float value);

	GETTER_NAMED(tesselation_constant.tilling_scale, tilingScale)


	GETTER(TerrainTextureWidth)
	GETTER(TerrainTextureHeight)
	ID3D11ShaderResourceView* GetTerrainDataView() const
	{
		return terrainTextureShaderResourceView.Get();
	}

	// コライダー

	uint64_t GetTerrainDataHash(bool includeMasks = false) const;
	std::filesystem::path GetColliderVertexPath() const;
	bool BuildGpuColliderMesh(
		float minX,
		float maxX,
		float minZ,
		float maxZ,
		std::vector<Vector3>& vertices,
		std::vector<uint32_t>& indices);
	void BakeCollider();

	// 保存と読み込み

	bool SaveTerrainTexture(const std::string& filename);
	bool LoadTerrainTexture(const std::string& filename);
	bool SaveTerrainMemory(std::vector<uint8_t>& bytes) const;
	bool LoadTerrainMemory(const std::vector<uint8_t>& bytes);
	std::string SaveSettingsJson() const;
	bool LoadSettingsJson(const std::string& text);
	void UseEmbeddedStorage() { terrainFilePath.clear(); }

	// デカール（Transformはワールド座標、ScaleのXZが幅と奥行き）

	static constexpr int MaxTerrainDecals = 10;
	void AddDecal(const std::string& path, const Transform& transform, float opacity = 1.0f);
	void ClearDecals();
	GETTER(terrainDecals)

private:
	friend class VstgEditorScene;

	// 定数

	static constexpr int MaxTerrainLayers = 16;
	static constexpr int TerrainTextureWidth = 1024;
	static constexpr int TerrainTextureHeight = 1024;

	// 頂点

	struct TerrainVertex
	{
		Vector3 position;
		Vector3 normal;
		Vector2 texcoord;
	};

	// 定数バッファ

	struct CbMaterial
	{
		Color baseColor;
		Color emissiveColor;
		Color emissionColor;
		Color fresnelColor;

		float metalness;
		float roughness;
		float occlusion;
		float occlusionStrength;

		float shadowStrength;
		float fresnelPower;
		float fresnelStrength;
		int useMetalnessTexture;

		int useRoughnessTexture;
		int useOcclusionTexture;
		int useEmissiveTexture;
		int isFlatShading;

		int useBaseColorTexture;
		int dummy[3];
		// Match the shared PBR material buffer; transmission is unused by terrain.
		float transmission = 0.0f;
		float indexOfRefraction = 1.45f;
		float refractionDistance = 0.0f;
		float transmissionDummy = 0.0f;
	};

	struct CbTerrainObject
	{
		Matrix world;
		float terrainSize;
		float heightMapTexelSize;
		float dummy[2];
	};

	struct CbTessellation
	{
		float edge_factor = 4.0f;
		float inner_factor = 4.0f;
		float height_scaler = 25.0f;
		float tilling_scale = 70.0f;
	};

	struct CbTerrainColliderBuild
	{
		float terrainSize;
		float heightMapTexelSize;
		float heightScaler;
		float dummy0;
		int minGridX;
		int minGridZ;
		int segmentCountX;
		int segmentCountZ;
		int totalSegmentCountX;
		int totalSegmentCountZ;
		int vertexLineCount;
		int dummy1;
	};

	struct CbTerrainLayer
	{
		int layerCount = 0;
		int brushPreviewMode = 0;
		int brushFlags = 0;
		int navMeshMaskInitialized = 0;
		Vector4 brushArea = {};
		Vector4 brushParams = {};
	};

	struct CbTerrainDecal
	{
		std::array<Matrix, MaxTerrainDecals> worldToDecal;
		std::array<Vector4, MaxTerrainDecals> parameters;
		int count = 0;
		float dummy[3] = {};
	};

	// 地形レイヤー

	struct TerrainLayer
	{
		std::string name;
		std::string baseColorPath;
		std::string normalPath;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> baseColorView;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> normalView;
	};

	// GPUリソース生成

	void InitializeGpuResources();
	void CreateGridMesh(ID3D11Device* device);
	void CreateTerrainTexture(ID3D11Device* device);
	void UploadTerrainTexture(ID3D11DeviceContext* dc);
	void ClearTerrainTexture();
	bool LoadTerrainImage(
		const DirectX::TexMetadata& sourceMetadata,
		const DirectX::ScratchImage& sourceImage);

	// 地形メッシュ

	void BuildTerrainMesh(
		float minX,
		float maxX,
		float minZ,
		float maxZ,
		std::vector<TerrainVertex>& vertices,
		std::vector<uint32_t>& indices) const;
	void MarkTerrainMeshDirty();

	// 定数バッファ更新

	void UpdateTerrainObjectConstantBuffer(ID3D11DeviceContext* dc);
	void UpdateMaterialConstantBuffer(ID3D11DeviceContext* dc);
	void BindDecals(ID3D11DeviceContext* dc);

	// 地形編集

	void PlayGrassRemovalEffect(const Vector3& worldPosition);

	// 地形レイヤー処理

	bool AddTerrainLayer(
		const std::string& baseColorPath,
		const std::string& normalPath);

	// 地形メッシュ設定

	float terrainSize = 500.0f;
	int gridResolution = 64;
	UINT indexCount = 0;
	CbTessellation tesselation_constant;

	// 地形メッシュ

	std::unique_ptr<Gpu::VertexBuffer> vertexBuffer;
	std::unique_ptr<Gpu::IndexBuffer> indexBuffer;
	bool terrainMeshDirty = true;

	// 定数バッファ

	std::unique_ptr<Gpu::ConstantBuffer> materialConstantBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> terrainObjectConstantBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> tesselationConstantBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> terrainLayerConstantBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> terrainDecalConstantBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> terrainColliderBuildConstantBuffer;

	// シェーダー

	std::unique_ptr<Gpu::VertexShader> terrainVertexShader;
	std::unique_ptr<Gpu::HullShader> terrainHullShader;
	std::unique_ptr<Gpu::DomainShader> terrainDomainShader;
	std::unique_ptr<Gpu::PixelShader> terrainPixelShader;
	std::unique_ptr<Gpu::ComputeShader> terrainColliderBuildComputeShader;

	// 地形テクスチャ

	std::vector<Vector4> terrainPixels;
	std::vector<float> navigationBaseHeights;
	bool navMeshMaskInitialized = false;
	bool terrainTextureDirty = true;
	mutable bool terrainEditHashDirty = true;
	mutable uint64_t terrainEditHash = 0;
	bool is_terrain_texture_clear_color = true;
	Color terrain_texture_clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
	Microsoft::WRL::ComPtr<ID3D11Texture2D> terrainTexture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> terrainTextureShaderResourceView;

	// 地形レイヤー

	std::vector<TerrainLayer> terrainLayers;
	std::shared_ptr<Texture> defaultBaseTexture;
	std::shared_ptr<Texture> defaultNormalTexture;

	// マテリアル

	Color baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
	Color emissiveColor = {0.0f, 0.0f, 0.0f, 1.0f};
	float metalness = 0.0f;
	float roughness = 1.0f;
	float occlusion = 1.0f;
	float occlusionStrength = 1.0f;
	float shadowStrength = 0.85f;

	// 距離フォグ

	bool distanceFogEnabled = true;
	float distanceFogStart = 18.0f;
	float distanceFogEnd = 65.0f;
	float distanceFogStrength = 0.9f;
	Color distanceFogColor = {0.38f, 0.46f, 0.54f, 1.0f};

	// 保存状態

	std::string terrainFilePath;
	std::string terrainIoMessage;
	bool pendingColliderRebuild = false;

	// 草描画

	std::unique_ptr<TerrainGrassRenderer> grassRenderer;
	TerrainGrassRenderer::Settings grassSettings;
	bool grassDirty = true;
	std::shared_ptr<Effect> grassRemovalEffect;
	Countdown grassRemovalEffectCooldown{0.0f};

	// デカール

	std::vector<TerrainDecal> terrainDecals;
public:
	SETTER_NAMED(tesselation_constant.tilling_scale, tilingScale, std::clamp(value, 1.0f, 300.0f))
};
