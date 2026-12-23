#pragma once

#include "Resource/VMDLModel.h"
#include "Rendering/Shader/Shader.h"
#include "Rendering/Core/RenderContext.h"
#include "Rendering/Core/PBRRenderParams.h"
#include "Rendering/Shader/SkinningData.h"

class MeshCache;

class ModelRenderer
{
public:
	ModelRenderer() = default;
	~ModelRenderer() = default;

	void Draw(ModelShaderId shaderId, std::shared_ptr<VMDLModel> model, const PBRRenderParams* params = nullptr);
	void DrawMeshCache(ModelShaderId shaderId, std::shared_ptr<MeshCache> meshCache, std::shared_ptr<VMDLModel> skeleton,
	                   const PBRRenderParams* params = nullptr);

	// 各マテリアルのシェーダーパスから描画パイプラインを選択する。
	void Draw(std::shared_ptr<VMDLModel> model, const PBRRenderParams* params = nullptr);
	void DrawMeshCache(std::shared_ptr<MeshCache> meshCache, std::shared_ptr<VMDLModel> skeleton, const PBRRenderParams* params = nullptr);

	void Render(const RenderContext& rc);

private:
	struct DrawInfo
	{
		ModelShaderId shaderId;
		std::shared_ptr<VMDLModel> model;
		std::shared_ptr<MeshCache> meshCache;
		const PBRRenderParams* params;
	};

	struct TransparencyDrawInfo
	{
		bool refractive = false;
		std::shared_ptr<ShaderProgram> shader;
		const VMDLModel::Mesh* mesh;
		Matrix renderScaleTransform;
		float distance;
		const PBRRenderParams* params;
	};

	std::vector<DrawInfo> drawInfos;
	std::vector<TransparencyDrawInfo> transparencyDrawInfos;

	std::unordered_set<std::string> reportedShaderErrors;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> transmissionBackground;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> transmissionBackgroundView;
};
