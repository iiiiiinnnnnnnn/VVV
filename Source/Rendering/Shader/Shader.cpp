#include "Shader.h"
#include "Core/Foundation/Console.h"
#include "Rendering/Core/Graphics.h"

#include "CommonBufferSlots.h"

static void BindMaterialSampler(ID3D11DeviceContext* context, D3D11_SHADER_VERSION_TYPE stage, uint32_t slot, ID3D11SamplerState* sampler)
{
	if (slot < Game::Graphics::CommonSamplerCount || slot >= D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT)
	{
		Console::LogThrow("共通サンプラースロットは上書きできません");
	}

	switch (stage)
	{
		case D3D11_SHVER_VERTEX_SHADER:
			context->VSSetSamplers(slot, 1, &sampler);
			break;
		case D3D11_SHVER_PIXEL_SHADER:
			context->PSSetSamplers(slot, 1, &sampler);
			break;
		case D3D11_SHVER_GEOMETRY_SHADER:
			context->GSSetSamplers(slot, 1, &sampler);
			break;
		default:
			break;
	}
}

static bool IsSharedShaderBuffer(uint32_t slot)
{
	return slot >= COMMON_CAMERA_SLOT && slot <= COMMON_SHADOW_SLOT;
}

static void BindShaderBuffer(ID3D11DeviceContext* context, D3D11_SHADER_VERSION_TYPE stage, uint32_t slot, ID3D11Buffer* buffer)
{
	switch (stage)
	{
		case D3D11_SHVER_VERTEX_SHADER:
			context->VSSetConstantBuffers(slot, 1, &buffer);
			break;
		case D3D11_SHVER_PIXEL_SHADER:
			context->PSSetConstantBuffers(slot, 1, &buffer);
			break;
		case D3D11_SHVER_GEOMETRY_SHADER:
			context->GSSetConstantBuffers(slot, 1, &buffer);
			break;
		default:
			break;
	}
}

static void BindShaderResource(ID3D11DeviceContext* context, D3D11_SHADER_VERSION_TYPE stage, uint32_t slot,
	ID3D11ShaderResourceView* resource)
{
	switch (stage)
	{
		case D3D11_SHVER_VERTEX_SHADER:
			context->VSSetShaderResources(slot, 1, &resource);
			break;
		case D3D11_SHVER_PIXEL_SHADER:
			context->PSSetShaderResources(slot, 1, &resource);
			break;
		case D3D11_SHVER_GEOMETRY_SHADER:
			context->GSSetShaderResources(slot, 1, &resource);
			break;
		default:
			break;
	}
}

void ShaderProgram::InitializeGPU(ID3D11Device* device, std::span<const uint8_t> compiled)
{
	bytecode.assign(compiled.begin(), compiled.end());
	HRESULT result = E_NOTIMPL;
	switch (reflection.Get_stage())
	{
		case D3D11_SHVER_VERTEX_SHADER:
			result = device->CreateVertexShader(bytecode.data(), bytecode.size(), nullptr, vertexShader.GetAddressOf());
			break;
		case D3D11_SHVER_PIXEL_SHADER:
			result = device->CreatePixelShader(bytecode.data(), bytecode.size(), nullptr, pixelShader.GetAddressOf());
			break;
		case D3D11_SHVER_GEOMETRY_SHADER:
			result = device->CreateGeometryShader(bytecode.data(), bytecode.size(), nullptr, geometryShader.GetAddressOf());
			break;
		default:
			break;
	}
	if (FAILED(result)) Console::LogThrow("リフレクション用シェーダーの作成に失敗しました: " + path);

	buffers.resize(reflection.Get_buffers().size());
	for (size_t i = 0; i < buffers.size(); ++i)
	{
		const auto& buffer = reflection.Get_buffers()[i];
		if (IsSharedShaderBuffer(buffer.slot)) continue;
		if (!buffer.size || buffer.size > D3D11_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16)
			Console::LogThrow("リフレクション対象の定数バッファサイズが不正です: " + buffer.name);

		D3D11_BUFFER_DESC description{};
		description.ByteWidth = (buffer.size + 15) & ~15u;
		description.Usage = D3D11_USAGE_DYNAMIC;
		description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if (FAILED(device->CreateBuffer(&description, nullptr, buffers[i].buffer.GetAddressOf())))
			Console::LogThrow("リフレクション用定数バッファの作成に失敗しました: " + buffer.name);
	}
}

void ShaderProgram::CreateInputLayout(ID3D11Device* device, const std::string& layout)
{
	if (!vertexShader) Console::LogThrow("入力レイアウトには頂点シェーダーが必要です: " + path);

	if (inputLayout && inputLayoutName == layout) return;

	if (inputLayout && inputLayoutName != layout)
		Console::LogThrow("互換性のない頂点レイアウト間で頂点シェーダーが共有されています: " + path);

	const auto* elements = layout == "Model" ? ShaderInputLayout::Model : layout == "Widget" ? ShaderInputLayout::Sprite : nullptr;
	const UINT count = layout == "Model" ? 6 : layout == "Widget" ? 3 : 0;
	if (!elements || FAILED(device->CreateInputLayout(elements, count, bytecode.data(), bytecode.size(), inputLayout.GetAddressOf())))
		Console::LogThrow("頂点シェーダーが選択した頂点レイアウトに対応していません: " + path);

	inputLayoutName = layout;
}

bool ShaderProgram::IsDrawable() const
{
	return pixelShader && vertex && vertex->inputLayout && pipelineError.empty() && (domain == "Model" || domain == "Widget");
}

std::vector<const ShaderReflection::Parameter*> ShaderProgram::Get_parameters() const
{
	std::vector<const ShaderReflection::Parameter*> result;
	std::unordered_set<std::string> names;

	for (const auto* stage : GetStages())
	{
		if (!stage) continue;

		for (const auto& buffer : stage->reflection.Get_buffers())
			for (const auto& parameter : buffer.parameters)
				if (!parameter.readOnly && !parameter.hidden && parameter.defaultValue && names.insert(parameter.name).second)
					result.push_back(&parameter);

		for (const auto& parameter : stage->reflection.Get_resources())
			if (!parameter.readOnly && parameter.defaultValue && names.insert(parameter.name).second) result.push_back(&parameter);
	}

	return result;
}

static bool ShaderCondition(const MaterialMap::Value* value)
{
	if (!value) return false;

	return std::visit(
		[](const auto& stored) -> bool {
			using T = std::decay_t<decltype(stored)>;
			if constexpr (std::is_arithmetic_v<T>) return stored != 0;
			else return false;
		},
		*value);
}

void ShaderProgram::Bind(ID3D11DeviceContext* context, const MaterialMap& parameters, const MaterialMap& overrides)
{
	if (!IsDrawable()) Console::LogThrow("マテリアルシェーダー構成を利用できません: " + path + ": " + pipelineError);

	vertex->BindStage(context, parameters, overrides, *this);

	const auto* condition = overrides.FindValue(geometryCondition);
	if (!condition) condition = parameters.FindValue(geometryCondition);
	if (geometry && (geometryCondition.empty() || ShaderCondition(condition))) geometry->BindStage(context, parameters, overrides, *this);
	else context->GSSetShader(nullptr, nullptr, 0);
	BindStage(context, parameters, overrides, *this);
}

void ShaderProgram::BindStage(ID3D11DeviceContext* context, const MaterialMap& parameters, const MaterialMap& overrides,
	const ShaderProgram& pipeline)
{
	const auto stage = reflection.Get_stage();
	if (vertexShader)
	{
		context->VSSetShader(vertexShader.Get(), nullptr, 0);
		context->IASetInputLayout(inputLayout.Get());
	}
	if (pixelShader) context->PSSetShader(pixelShader.Get(), nullptr, 0);
	if (geometryShader) context->GSSetShader(geometryShader.Get(), nullptr, 0);

	for (size_t i = 0; i < buffers.size(); ++i)
	{
		const auto& description = reflection.Get_buffers()[i];
		if (IsSharedShaderBuffer(description.slot)) continue;

		auto bytes = description.initialData;
		bytes.resize((description.size + 15) & ~15u);
		for (const auto& parameter : description.parameters)
		{
			if (parameter.hidden) continue;

			const auto* value = overrides.FindValue(parameter.name);
			if (value && parameter.Write(bytes, *value)) continue;

			bool automaticFlag = false;
			for (const auto& [textureName, flagName] : pipeline.textureFlags)
			{
				if (flagName != parameter.name) continue;
				const auto* textureValue = overrides.FindValue(textureName);
				if (!textureValue) textureValue = parameters.FindValue(textureName);
				const auto* texture = textureValue ? std::get_if<MaterialTexture>(textureValue) : nullptr;
				const bool assigned = texture && texture->assigned && texture->view;
				MaterialMap::Value flag = int(assigned);
				if (parameter.scalarType == D3D_SVT_BOOL) flag = assigned;
				else if (parameter.scalarType == D3D_SVT_UINT) flag = uint32_t(assigned);
				else if (parameter.scalarType == D3D_SVT_FLOAT) flag = float(assigned);
				automaticFlag = parameter.Write(bytes, flag);
				break;
			}

			if (automaticFlag || parameter.readOnly) continue;

			value = parameters.FindValue(parameter.name);
			if (value && parameter.Write(bytes, *value)) continue;

			value = pipeline.defaults.FindValue(parameter.name);
			if (!value) value = defaults.FindValue(parameter.name);
			if (value) parameter.Write(bytes, *value);
		}
		auto& state = buffers[i];
		if (state.uploaded != bytes)
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (FAILED(context->Map(state.buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
				Console::LogThrow("リフレクション用バッファの更新に失敗しました: " + description.name);

			std::memcpy(mapped.pData, bytes.data(), bytes.size());
			context->Unmap(state.buffer.Get(), 0);
			state.uploaded = std::move(bytes);
		}
		BindShaderBuffer(context, stage, description.slot, state.buffer.Get());
	}
	for (const auto& resource : reflection.Get_resources())
	{
		if (resource.typeName == "Sampler")
		{
			if (resource.readOnly) continue;

			const auto* value = overrides.FindValue(resource.name);
			if (!value || !resource.Accepts(*value)) value = parameters.FindValue(resource.name);
			if (!value || !resource.Accepts(*value)) value = pipeline.defaults.FindValue(resource.name);
			if (!value || !resource.Accepts(*value)) value = defaults.FindValue(resource.name);
			if (!value || !resource.Accepts(*value)) value = &*resource.defaultValue;
			auto* sampler = Game::Graphics::Instance().GetMaterialSampler(std::get<MaterialSampler>(*value));
			BindMaterialSampler(context, stage, resource.slot, sampler);
			continue;
		}

		if (!resource.texture) continue;

		const auto alias = pipeline.resourceAliases.find(resource.name);
		const auto& name = alias == pipeline.resourceAliases.end() ? resource.name : alias->second;
		const auto* value = overrides.FindValue(name);
		if ((!value || !resource.Accepts(*value)) && !resource.readOnly) value = parameters.FindValue(name);
		const auto* texture = value && resource.Accepts(*value) ? std::get_if<MaterialTexture>(value) : nullptr;
		if ((!texture || !texture->view) && (!texture || !texture->assigned) && !resource.readOnly)
		{
			const auto* fallback = pipeline.defaults.FindValue(name);
			if (fallback && resource.Accepts(*fallback)) texture = std::get_if<MaterialTexture>(fallback);
		}

		BindShaderResource(context, stage, resource.slot, texture ? texture->view.Get() : nullptr);
	}
}

void ShaderProgram::UnbindStage(ID3D11DeviceContext* context) const
{
	const auto stage = reflection.Get_stage();

	for (const auto& buffer : reflection.Get_buffers())
		if (!IsSharedShaderBuffer(buffer.slot)) BindShaderBuffer(context, stage, buffer.slot, nullptr);

	for (const auto& resource : reflection.Get_resources())
	{
		if (resource.texture) BindShaderResource(context, stage, resource.slot, nullptr);
	}

	if (vertexShader)
	{
		context->VSSetShader(nullptr, nullptr, 0);
		context->IASetInputLayout(nullptr);
	}
	if (pixelShader) context->PSSetShader(nullptr, nullptr, 0);
	if (geometryShader) context->GSSetShader(nullptr, nullptr, 0);
}

void ShaderProgram::Unbind(ID3D11DeviceContext* context) const
{
	UnbindStage(context);
	if (geometry) geometry->UnbindStage(context);
	if (vertex) vertex->UnbindStage(context);
}
