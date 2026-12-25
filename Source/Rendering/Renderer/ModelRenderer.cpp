#include "ModelRenderer.h"

#include <ProfileKit/ProfileKit.h>

#include "Rendering/Core/MaterialManager.h"
#include "Rendering/Core/Graphics.h"
#include "Resource/MeshCache.h"

namespace
{
	Color ModelMaterialColor(const Material& material, const char* name, const Color& fallback)
	{
		if (const auto* value = material.parameters.Find<Color>(name)) return *value;

		if (const auto* value = material.parameters.Find<Vector4>(name))
			return Color(value->x, value->y, value->z, value->w);

		return fallback;
	}

	MaterialMap ModelDrawParameters(const RenderContext& rc, const Material& material, const PBRRenderParams* params,
		const MaterialMap* values, ID3D11ShaderResourceView* background)
	{
		MaterialMap result;
		if (values) result = *values;
		if (rc.renderSettings.pointMaterialTextures) result.Set("materialSampler0", MaterialSampler::PointWrapBaseLevel);
		const auto texture = [&](const std::string& name, ID3D11ShaderResourceView* view) {
			MaterialTexture value;
			value.view = view;
			value.assigned = view != nullptr;
			result.Set(name, value);
		};
		for (int i = 0; i < ShadowMapContext::CascadeCount; ++i)
		{
			texture("shadowMaps[" + std::to_string(i) + "]", rc.shadowMapContext.shadowMaps[i]);
		}
		texture("lut_ggx", rc.iblContext.ggxLookUpTableMap);
		texture("specular_pmrem", rc.iblContext.specularPremappingRadianceEnvironmentMap);
		texture("diffuse_iem", rc.iblContext.diffuseIrradianceEnvironmentMap);
		texture("transmissionBackground", background);
		result.Set("vivDir", params ? params->vibrationDirection : Vector3::Zero);
		result.Set("vivPower", params ? params->vibrationPower : 0.0f);
		if (params && params->dissolveAmount != 0)
			result.Set("dissolveAmount", std::clamp(params->dissolveAmount, 0.0f, 1.0f));

		const auto* overrideColor = result.Find<Color>("baseColor");
		Color baseColor = overrideColor ? *overrideColor
										: ModelMaterialColor(material, "baseColor",
											  material.parameters.Get<Color>("baseColor", Color(1, 1, 1, 1)));
		if (params) baseColor *= params->baseColorTint;
		result.Set("baseColor", baseColor);
		// 値を直接指定したらテクスチャは使わない
		if (const auto* metalness = result.Find<float>("metalness"))
		{
			result.Set("metalness", std::clamp(*metalness, 0.0f, 1.0f));
			result.Set("useMetalnessTexture", 0);
		}
		if (const auto* roughness = result.Find<float>("roughness"))
		{
			result.Set("roughness", std::clamp(*roughness, 0.0001f, 1.0f));
			result.Set("useRoughnessTexture", 0);
		}
		const auto* overrideTransmission = result.Find<float>("transmission");
		const float transmission = overrideTransmission ? *overrideTransmission
														: material.parameters.Get<float>("transmission", 0.0f);

		if (transmission > 0)
		{
			result.Set("isFlatShading", 1);
			result.Set("metalness", 0.0f);
			result.Set(
				"roughness", std::clamp(material.parameters.Get<float>("crystalRoughness", 0.12f), 0.0001f, 1.0f));
			result.Set("useMetalnessTexture", 0);
			result.Set("useRoughnessTexture", 0);
			result.Set("occlusionStrength", 0.0f);
			result.Set("fresnelStrength", 0.0f);
		}
		if (params && params->justDodgeUnlit)
		{
			result.Set("elapsedTime", params->justDodgeFade.x);
			result.Set("lifetime", params->justDodgeFade.y);
			result.Set("fadeInDuration", params->justDodgeFade.z);
			result.Set("fadeOutDuration", params->justDodgeFade.w);
		}
		return result;
	}
}

// 箱描画
void ModelRenderer::Draw(std::shared_ptr<VMDLModel> model, const PBRRenderParams* params)
{
	DrawInfo& drawInfo = drawInfos.emplace_back();
	drawInfo.model = model;
	drawInfo.params = params;
}

// MeshCacheを描画待ちへ追加
void ModelRenderer::DrawMeshCache(std::shared_ptr<MeshCache> meshCache,
	std::shared_ptr<VMDLModel> skeleton, const PBRRenderParams* params)
{
	if (!meshCache || !skeleton) return;

	DrawInfo& drawInfo = drawInfos.emplace_back();
	drawInfo.model = std::move(skeleton);
	drawInfo.meshCache = std::move(meshCache);
	drawInfo.params = params;
}

void ModelRenderer::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();

	auto* dc = rc.deviceContext;
	rc.graphics->BindCommonSamplers(dc);

	auto& manager = MaterialManager::Instance();
	ID3D11ShaderResourceView* background = nullptr;

	const auto drawMesh = [&](const VMDLModel::Mesh& mesh, const Matrix& transform,
							  const std::shared_ptr<ShaderProgram>& selected, const PBRRenderParams* params,
							  bool transparent) {
		UINT stride = sizeof(VMDLModel::Vertex);
		mesh.geometry->vertexBuffer->Bind(dc, stride, 0, 0);
		mesh.geometry->indexBuffer->Bind(dc, DXGI_FORMAT_R32_UINT, 0);
		Gpu::VertexBuffer::SetTopology(dc, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		SkinningData skinning{};
		if (mesh.bones.empty()) skinning.boneTransforms[0] = mesh.node->worldTransform * transform;
		else
			for (size_t i = 0; i < mesh.bones.size() && i < std::size(skinning.boneTransforms); ++i)
				skinning.boneTransforms[i] =
					mesh.bones[i].offsetTransform * mesh.bones[i].node->worldTransform * transform;
		rc.graphics->UpdateSkinningData(skinning);

		const auto drawMode = [&](ShadingMode mode) {
			const MaterialMap* values = nullptr;
			if (params)
			{
				const auto found = params->materials.find(mesh.material->name);
				if (found != params->materials.end()) values = &found->second;
			}
			MaterialMap preview;
			if (mode != ShadingMode::Shading)
			{
				if (values) preview = *values;
				preview.Set("transmission", 0.0f);
				if (mode == ShadingMode::Solid || mode == ShadingMode::SolidAndWire)
				{
					if (!preview.Find<Color>("baseColor")) preview.Set("baseColor", Color(0.72f, 0.72f, 0.75f, 1));
					preview.Set("useBaseColorTexture", 0);
				}
				else if (mode == ShadingMode::Wire)
				{
					preview.Set("baseColor", Color(0.08f, 0.08f, 0.08f, 1));
					preview.Set("useBaseColorTexture", 0);
				}
				values = &preview;
			}
			auto program = selected;
			if (params && params->justDodgeUnlit) program = manager.FindShader("JustDodgeUnlit.cso");
			else if ((params && params->unlit) || mode == ShadingMode::Unlit || mode == ShadingMode::Wire)
				program = manager.FindShader("UnlitPS.cso");
			if (!program || !program->IsDrawable() || program->domain != "Model")
			{
				const std::string message = mesh.material->shaderPath + ": " +
											(program ? program->pipelineError : "マテリアルシェーダーを利用できません");
				if (reportedShaderErrors.insert(message).second) Console::Log(message);
				return;
			}
			auto overrides = ModelDrawParameters(rc, *mesh.material, params, values, background);
			const auto* transmissionValue = overrides.Find<float>("transmission");
			const float transmission = transmissionValue
										   ? *transmissionValue
										   : mesh.material->parameters.Get<float>("transmission", 0.0f);
			(transparent ? *rc.graphics->TransparentBlendState : *rc.graphics->OpaqueBlendState).Bind(dc);
			((transparent || (mode == ShadingMode::Wire && rc.renderSettings.shadingMode == ShadingMode::SolidAndWire))
					? *rc.graphics->DepthReadState
					: *rc.graphics->DepthWriteState)
				.Bind(dc);
			if (mode == ShadingMode::Wire) rc.graphics->WireframeRasterizerState->Bind(dc);
			else
				(transparent && transmission > 0 ? *rc.graphics->BackCullRasterizerState
												 : *rc.graphics->SolidRasterizerState)
					.Bind(dc);
			try
			{
				program->Bind(dc, mesh.material->parameters, overrides);
				mesh.geometry->indexBuffer->Draw(dc, mesh.indexCount);
			}
			catch (const std::exception& error)
			{
				const std::string message = program->path + ": " + error.what();
				if (reportedShaderErrors.insert(message).second) Console::Log(message);
			}
			program->Unbind(dc);
		};
		drawMode(rc.renderSettings.shadingMode);
		if (rc.renderSettings.shadingMode == ShadingMode::SolidAndWire)
		{
			const auto depth = Gpu::DepthStencilState::Capture(dc);
			const auto rasterizer = Gpu::RasterizerState::Capture(dc);
			drawMode(ShadingMode::Wire);
			Gpu::DepthStencilState::Restore(dc, depth);
			Gpu::RasterizerState::Restore(dc, rasterizer.Get());
		}
	};
	for (const auto& info : drawInfos)
	{
		if (!info.model) continue;
		const auto transform = info.model->GetRenderScaleTransform();
		const auto& meshes = info.meshCache ? info.meshCache->Get_meshes() : info.model->Get_meshes();
		for (const auto& mesh : meshes)
		{
			if (!mesh.isDraw || !mesh.material || !mesh.node || !mesh.geometry || !mesh.indexCount) continue;
			auto program = manager.FindShader(mesh.material->shaderPath.empty() ? "PBRPS.cso" : mesh.material->shaderPath);
			float alpha = ModelMaterialColor(*mesh.material, "baseColor",
				mesh.material->parameters.Get<Color>("baseColor", Color(1, 1, 1, 1)))
							  .w;
			float transmission = mesh.material->parameters.Get<float>("transmission", 0.0f);
			if (info.params)
			{
				const auto found = info.params->materials.find(mesh.material->name);
				if (found != info.params->materials.end())
				{
					if (const auto* color = found->second.Find<Color>("baseColor")) alpha = color->w;
					if (const auto* value = found->second.Find<float>("transmission")) transmission = *value;
				}
			}
			if (rc.renderSettings.shadingMode != ShadingMode::Shading) transmission = 0;
			if ((info.params && info.params->justDodgeUnlit) || mesh.material->alphaMode == AlphaMode::Blend ||
				transmission > 0 || (alpha > 0.01f && alpha < 0.99f))
			{
				auto& transparent = transparencyDrawInfos.emplace_back();
				transparent.refractive = transmission > 0;
				transparent.shader = program;
				transparent.mesh = &mesh;
				transparent.renderScaleTransform = transform;
				transparent.params = info.params;
				const Vector3 position = (mesh.node->worldTransform * transform).Translation();
				transparent.distance = rc.camera ? rc.camera->GetFront().Dot(position - rc.camera->GetEye()) : 0;
			}
			else drawMesh(mesh, transform, program, info.params, false);
		}
	}
	drawInfos.clear();
	// Copy the opaque scene before rendering refractive surfaces; never sample the active RTV.
	Gpu::PixelShader::UnbindShaderResources(dc, 5);

	const bool needsTransmission = std::any_of(transparencyDrawInfos.begin(), transparencyDrawInfos.end(),
		[](const TransparencyDrawInfo& info) { return info.refractive; });
	bool backgroundAvailable = false;
	if (needsTransmission)
	{
		auto target = RenderOutput::GetColorTarget(dc);
		Microsoft::WRL::ComPtr<ID3D11Resource> resource;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
		if (target) target->GetResource(resource.GetAddressOf());
		if (resource) resource.As(&source);
		if (source)
		{
			D3D11_TEXTURE2D_DESC desc{}, previous{};
			source->GetDesc(&desc);
			if (transmissionBackground) transmissionBackground->GetDesc(&previous);
			if (desc.SampleDesc.Count == 1 && desc.ArraySize == 1)
			{
				if (!transmissionBackground || !transmissionBackgroundView || desc.Width != previous.Width ||
					desc.Height != previous.Height || desc.Format != previous.Format ||
					desc.MipLevels != previous.MipLevels)
				{
					transmissionBackgroundView.Reset();
					transmissionBackground.Reset();
					desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
					desc.Usage = D3D11_USAGE_DEFAULT;
					desc.CPUAccessFlags = 0;
					desc.MiscFlags = 0;

					auto device = Game::Graphics::Instance().GetDevice();
					if (SUCCEEDED(device->CreateTexture2D(&desc, nullptr, transmissionBackground.GetAddressOf())))
						device->CreateShaderResourceView(
							transmissionBackground.Get(), nullptr, transmissionBackgroundView.GetAddressOf());
				}
				if (transmissionBackgroundView)
				{
					Texture::Copy(dc, transmissionBackground.Get(), source.Get());
					backgroundAvailable = true;
				}
			}
		}
	}
	background = backgroundAvailable ? transmissionBackgroundView.Get() : nullptr;

	std::sort(transparencyDrawInfos.begin(), transparencyDrawInfos.end(),
		[](const auto& left, const auto& right) { return left.distance > right.distance; });
	for (const auto& info : transparencyDrawInfos)
		drawMesh(*info.mesh, info.renderScaleTransform, info.shader, info.params, true);
	transparencyDrawInfos.clear();
	rc.graphics->DepthWriteState->Bind(dc);
	rc.graphics->SolidRasterizerState->Bind(dc);
}
