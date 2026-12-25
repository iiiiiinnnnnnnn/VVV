#pragma once


#include "Gameplay/Camera/Camera.h"
#include "Rendering/Shader/ShadowData.h"

class LightManager;
class DepthTarget;
class Terrain;
namespace Game { class Graphics; }

// レンダリング設定
enum class ShadingMode { Shading, Unlit, Solid, Wire, SolidAndWire };

struct TerrainBrushPreview
{
	const Terrain* terrain = nullptr;
	int mode = 0;
	int flags = 0;
	Vector4 area = {};
	Vector4 parameters = {};
	ID3D11ShaderResourceView* texture = nullptr;
};

struct RenderSettings
{
	bool showDebug = false;
	bool showComponentDebug = true;
	bool showColliderDebug = true;
	bool showNavMeshDebug = true;
	bool showLightDebug = true;
	bool showGrass = true;
	bool showFog = true;
	ShadingMode shadingMode = ShadingMode::Shading;
	const TerrainBrushPreview* terrainBrushPreview = nullptr;
	bool pointMaterialTextures = false;
	bool distanceFogEnabled = true;
	float distanceFogStart = 18.0f;
	float distanceFogEnd = 65.0f;
	float distanceFogStrength = 0.9f;
	Color distanceFogColor = {0.38f, 0.46f, 0.54f, 1.0f};
};

// シャドウマップの描画情報
struct ShadowMapContext
{
	static constexpr int CascadeCount = ShadowData::CascadeCount;
	std::array<ID3D11ShaderResourceView*, CascadeCount> shadowMaps{};
	std::array<Matrix, CascadeCount> lightViewProjections{};
	Vector4 cascadeSplits = {};
	Color shadowColor = {0.2f, 0.2f, 0.2f, 1.0f};
	float shadowBias = 0.001f;
	int pcfKernelSize = 2;
};

// IBL の描画情報
struct IBLContext
{
	ID3D11ShaderResourceView* diffuseIrradianceEnvironmentMap = nullptr;
	ID3D11ShaderResourceView* specularPremappingRadianceEnvironmentMap = nullptr;
	ID3D11ShaderResourceView* ggxLookUpTableMap = nullptr;
};

// 描画に必要な参照と設定を渡す。GPUリソースの生成・所有・Bindは行わない。
struct RenderContext
{
	ID3D11DeviceContext* deviceContext = nullptr;
	DepthTarget* depthTarget = nullptr;
	Game::Graphics* graphics = nullptr;
	Camera* camera = nullptr;
	LightManager* lightManager = nullptr;

	RenderSettings			renderSettings;
	ShadowMapContext			shadowMapContext;
	IBLContext					iblContext;
	float underwaterBlend = 0.0f;
	Matrix underwaterInverseWorld = Matrix::Identity;
};
