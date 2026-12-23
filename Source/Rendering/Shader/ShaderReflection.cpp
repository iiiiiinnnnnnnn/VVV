#include "ShaderReflection.h"
#include "Rendering/Core/Graphics.h"
#include "Core/Foundation/Console.h"

#include <d3dcompiler.h>

#include "CommonBufferSlots.h"

// valueがこのパラメータに設定可能かどうかを調べる
bool ShaderReflection::Parameter::Accepts(const MaterialMap::Value& value) const
{
	if (!defaultValue) return false;

	// サンプラーの種類と番号を確認
	if (const auto* sampler = std::get_if<MaterialSampler>(&value))
		return typeName == "Sampler" && static_cast<size_t>(*sampler) < MaterialSamplerNames.size();

	if (texture)
	{
		const auto* stored = std::get_if<MaterialTexture>(&value);
		if (!stored) return false;
		if (!stored->view) return true;

		D3D11_SHADER_RESOURCE_VIEW_DESC description{};
		stored->view->GetDesc(&description);

		return description.ViewDimension == dimension;
	}

	// 通常は同じ型だけを受け付ける
	if (defaultValue->index() == value.index()) return true;

	// float4には色も渡せる
	return std::holds_alternative<Vector4>(*defaultValue) && std::holds_alternative<Color>(value);
}

// 定数バッファの指定位置へ値を書き込む
bool ShaderReflection::Parameter::Write(std::span<uint8_t> bytes, const MaterialMap::Value& value) const
{
	if (!Accepts(value) || texture || typeName == "Sampler" || offset > bytes.size() || size > bytes.size() - offset)
		return false;

	auto* destination = bytes.data() + offset;

	return std::visit(
		[&](const auto& stored) -> bool {
			using T = std::decay_t<decltype(stored)>;

			if constexpr (std::is_same_v<T, bool>)
			{
				// シェーダーのboolは4バイトで渡す
				const uint32_t bits = stored ? 1u : 0u;

				if (size < sizeof(bits)) return false;

				std::memcpy(destination, &bits, sizeof(bits));
			}
			else if constexpr (std::is_same_v<T, Matrix>)
			{
				if (size < sizeof(Matrix)) return false;

				// 行列の並びをシェーダー側に合わせる
				const Matrix matrix = variableClass == D3D_SVC_MATRIX_COLUMNS ? stored.Transpose() : stored;
				std::memcpy(destination, &matrix, sizeof(matrix));
			}
			else if constexpr (std::is_same_v<T, MaterialTexture> || std::is_same_v<T, std::string> ||
							   std::is_same_v<T, MaterialSampler>)
				return false;
			else
			{
				if (size < sizeof(T)) return false;

				std::memcpy(destination, &stored, sizeof(T));
			}

			return true;
		},
		value);
}

// 前のシェーダーの出力を、このシェーダーの入力に使えるか調べる
bool ShaderReflection::AcceptsInputFrom(const ShaderReflection& previous) const
{
	for (const auto& input : inputs)
	{
		if (!input.usedMask) continue;
		if (input.systemValue != D3D_NAME_UNDEFINED && input.systemValue != D3D_NAME_POSITION) continue;

		// 入力名・番号・型と、必要な成分を比べる
		const auto found = std::find_if(previous.outputs.begin(), previous.outputs.end(), [&](const Signature& output) {
			return _stricmp(input.semantic.c_str(), output.semantic.c_str()) == 0 && input.index == output.index &&
				   input.type == output.type && (output.mask & input.usedMask) == input.usedMask;
		});
		if (found == previous.outputs.end()) return false;
	}

	return true;
}

// 定数バッファのデータをC++の値に戻す
std::optional<MaterialMap::Value> ShaderReflection::Parameter::Read(std::span<const uint8_t> bytes) const
{
	if (offset > bytes.size() || size > bytes.size() - offset) return std::nullopt;

	const auto* data = bytes.data() + offset;

	// 行列は4行4列だけを扱う
	if (variableClass == D3D_SVC_MATRIX_ROWS || variableClass == D3D_SVC_MATRIX_COLUMNS)
	{
		if (rows != 4 || columns != 4 || size < sizeof(Matrix)) return std::nullopt;

		Matrix matrix;
		std::memcpy(&matrix, data, sizeof(matrix));
		if (variableClass == D3D_SVC_MATRIX_COLUMNS) matrix = matrix.Transpose();

		return matrix;
	}

	// floatとベクトルを読む
	if (scalarType == D3D_SVT_FLOAT)
	{
		float values[4]{};

		if (columns > 4 || size < columns * sizeof(float)) return std::nullopt;

		std::memcpy(values, data, columns * sizeof(float));

		switch (columns)
		{
		case 1:
			return values[0];
		case 2:
			return Vector2(values);
		case 3:
			return Vector3(values);
		case 4:
			return Vector4(values);
		}
	}

	// 整数とboolは4バイトで読む
	if (columns != 1 || size < 4) return std::nullopt;

	uint32_t bits = 0;
	std::memcpy(&bits, data, sizeof(bits));

	if (scalarType == D3D_SVT_BOOL) return bits != 0;

	if (scalarType == D3D_SVT_UINT) return bits;

	if (scalarType == D3D_SVT_INT)
	{
		int value = 0;
		std::memcpy(&value, &bits, sizeof(value));

		return value;
	}

	return std::nullopt;
}

// 配列や構造体を分けて、編集する項目を追加する
void ShaderReflection::AddType(ConstantBuffer& buffer, ID3D11ShaderReflectionType* type, const std::string& name,
	uint32_t offset, uint32_t size, std::span<const uint8_t> defaults, bool arrayElement)
{
	D3D11_SHADER_TYPE_DESC description{};
	if (FAILED(type->GetDesc(&description))) Console::LogThrow("シェーダー変数のリフレクションに失敗しました: " + name);

	// 配列は要素ごとに分ける
	if (description.Elements && !arrayElement)
	{
		// 要素の間隔を16バイト単位にそろえる
		const uint32_t stride = ((size + description.Elements - 1) / description.Elements + 15) & ~15u;
		if (!stride || (description.Elements - 1) * static_cast<uint64_t>(stride) >= size)
			Console::LogThrow("リフレクション対象の配列サイズが不正です: " + name);

		for (uint32_t i = 0; i < description.Elements; ++i)
			AddType(buffer, type, name + "[" + std::to_string(i) + "]", offset + i * stride,
				std::min(stride, size - i * stride), defaults, true);

		return;
	}

	// 構造体はメンバーごとに分ける
	if (description.Class == D3D_SVC_STRUCT)
	{
		for (uint32_t i = 0; i < description.Members; ++i)
		{
			auto* member = type->GetMemberTypeByIndex(i);
			D3D11_SHADER_TYPE_DESC memberDescription{};
			if (FAILED(member->GetDesc(&memberDescription)))
				Console::LogThrow("シェーダー構造体のリフレクションに失敗しました");

			// 次のメンバーの位置から、このメンバーの範囲を求める
			uint32_t end = size;
			if (i + 1 < description.Members)
			{
				D3D11_SHADER_TYPE_DESC next{};
				if (FAILED(type->GetMemberTypeByIndex(i + 1)->GetDesc(&next)))
					Console::LogThrow("シェーダー構造体のリフレクションに失敗しました");
				end = next.Offset;
			}

			if (memberDescription.Offset > end || end > size)
				Console::LogThrow("リフレクション対象の構造体レイアウトが不正です");

			AddType(buffer, member, name + "." + type->GetMemberTypeName(i), offset + memberDescription.Offset,
				end - memberDescription.Offset, defaults);
		}

		return;
	}

	// 通常の値は名前・型・位置を記録する
	Parameter parameter;
	parameter.name = name;
	parameter.buffer = buffer.name;
	parameter.slot = buffer.slot;
	parameter.offset = offset;
	parameter.size = size;
	parameter.rows = description.Rows;
	parameter.columns = description.Columns;
	parameter.scalarType = description.Type;
	parameter.variableClass = description.Class;
	parameter.readOnly = buffer.readOnly;

	// 内部用の項目と余白は表示しない
	parameter.hidden =
		name.starts_with("_") || name.find("padding") != std::string::npos || name.find("Padding") != std::string::npos;

	const char* scalar = description.Type == D3D_SVT_FLOAT	? "float"
						 : description.Type == D3D_SVT_INT	? "int"
						 : description.Type == D3D_SVT_UINT ? "uint"
						 : description.Type == D3D_SVT_BOOL ? "bool"
															: "unsupported";
	parameter.typeName = scalar;

	if (description.Rows > 1)
		parameter.typeName += std::to_string(description.Rows) + "x" + std::to_string(description.Columns);
	else if (description.Columns > 1) parameter.typeName += std::to_string(description.Columns);

	parameter.defaultValue = parameter.Read(defaults);
	buffer.parameters.push_back(std::move(parameter));
}

// ビルド済みCSOから、入出力・定数バッファ・リソースを読み取る
void ShaderReflection::Load(std::span<const uint8_t> bytecode, const std::vector<std::string>& readOnlyBuffers,
	const std::vector<std::string>& readOnlyResources, const std::vector<std::string>& readOnlyParameters)
{
	Microsoft::WRL::ComPtr<ID3D11ShaderReflection> reflection;
	if (FAILED(D3DReflect(bytecode.data(), bytecode.size(), IID_PPV_ARGS(reflection.GetAddressOf()))))
		Console::LogThrow("CSOに読み取り可能なリフレクション情報がありません");

	D3D11_SHADER_DESC shader{};
	if (FAILED(reflection->GetDesc(&shader))) Console::LogThrow("シェーダーのリフレクションに失敗しました");

	stage = static_cast<D3D11_SHADER_VERSION_TYPE>(D3D11_SHVER_GET_TYPE(shader.Version));

	buffers.clear();
	resources.clear();
	inputs.clear();
	outputs.clear();

	// シェーダーの入力を記録する
	for (uint32_t i = 0; i < shader.InputParameters; ++i)
	{
		D3D11_SIGNATURE_PARAMETER_DESC parameter{};
		if (FAILED(reflection->GetInputParameterDesc(i, &parameter)))
			Console::LogThrow("シェーダー入力のリフレクションに失敗しました");

		inputs.push_back({parameter.SemanticName, parameter.SemanticIndex, parameter.Mask, parameter.ReadWriteMask,
			parameter.ComponentType, parameter.SystemValueType});
	}

	// シェーダーの出力を記録する
	for (uint32_t i = 0; i < shader.OutputParameters; ++i)
	{
		D3D11_SIGNATURE_PARAMETER_DESC parameter{};
		if (FAILED(reflection->GetOutputParameterDesc(i, &parameter)))
			Console::LogThrow("シェーダー出力のリフレクションに失敗しました");

		outputs.push_back({parameter.SemanticName, parameter.SemanticIndex, parameter.Mask, parameter.ReadWriteMask,
			parameter.ComponentType, parameter.SystemValueType});
	}

	// 定数バッファの大きさと中身を記録する
	for (uint32_t i = 0; i < shader.ConstantBuffers; ++i)
	{
		auto* source = reflection->GetConstantBufferByIndex(i);
		D3D11_SHADER_BUFFER_DESC description{};
		if (FAILED(source->GetDesc(&description)) || description.Type != D3D_CT_CBUFFER) continue;

		D3D11_SHADER_INPUT_BIND_DESC binding{};
		if (FAILED(reflection->GetResourceBindingDescByName(description.Name, &binding))) continue;

		ConstantBuffer buffer;
		buffer.name = description.Name;
		buffer.slot = binding.BindPoint;
		buffer.size = description.Size;
		buffer.initialData.resize(buffer.size);
		// 共通バッファと指定されたバッファは編集させない
		buffer.readOnly =
			(buffer.slot >= COMMON_CAMERA_SLOT && buffer.slot <= COMMON_SHADOW_SLOT) ||
			std::find(readOnlyBuffers.begin(), readOnlyBuffers.end(), buffer.name) != readOnlyBuffers.end();

		for (uint32_t j = 0; j < description.Variables; ++j)
		{
			auto* variable = source->GetVariableByIndex(j);
			D3D11_SHADER_VARIABLE_DESC data{};
			if (FAILED(variable->GetDesc(&data))) Console::LogThrow("定数バッファのリフレクションに失敗しました");

			// シェーダーで使っていない変数は省く
			if (!(data.uFlags & D3D_SVF_USED)) continue;

			auto& defaults = buffer.initialData;

			if (data.StartOffset > defaults.size() || data.Size > defaults.size() - data.StartOffset)
				Console::LogThrow("リフレクション対象の変数範囲が不正です");

			// CSOに初期値があればコピーする
			if (data.DefaultValue) std::memcpy(defaults.data() + data.StartOffset, data.DefaultValue, data.Size);

			AddType(buffer, variable->GetType(), data.Name, data.StartOffset, data.Size, defaults);
		}

		buffers.push_back(std::move(buffer));
	}

	// テクスチャやサンプラーの名前とスロットを記録する
	for (uint32_t i = 0; i < shader.BoundResources; ++i)
	{
		D3D11_SHADER_INPUT_BIND_DESC binding{};
		if (FAILED(reflection->GetResourceBindingDesc(i, &binding)))
			Console::LogThrow("シェーダーリソースのリフレクションに失敗しました");

		if (binding.Type == D3D_SIT_CBUFFER) continue;

		const bool sampler = binding.Type == D3D_SIT_SAMPLER;
		// 共通サンプラーのスロットは予約済み
		const bool commonSampler = sampler && binding.BindPoint < Game::Graphics::CommonSamplerCount;

		if (sampler)
		{
			static constexpr std::array<const char*, Game::Graphics::CommonSamplerCount> names = {
				"linearWrap", "linearClamp", "pointWrap", "pointClamp", "anisotropicWrap"};

			if (!binding.BindCount || binding.BindPoint >= D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT ||
				binding.BindCount > D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT - binding.BindPoint)
				Console::LogThrow("サンプラースロットが不正です: " + std::string(binding.Name));

			if (commonSampler)
			{
				if (binding.BindCount != 1 || std::string(binding.Name) != names[binding.BindPoint])
					Console::LogThrow("共通サンプラースロットは予約されています: " + std::string(binding.Name));
			}
		}

		// リソースの配列も1つずつ登録する
		for (uint32_t j = 0; j < binding.BindCount; ++j)
		{
			Parameter parameter;
			parameter.name = binding.Name;
			if (binding.BindCount > 1) parameter.name += "[" + std::to_string(j) + "]";

			parameter.slot = binding.BindPoint + j;
			parameter.dimension = binding.Dimension;
			parameter.texture = binding.Type == D3D_SIT_TEXTURE;
			parameter.typeName = parameter.texture				   ? "Texture"
								 : binding.Type == D3D_SIT_SAMPLER ? "Sampler"
																   : "Resource";
			parameter.readOnly =
				(!parameter.texture && !sampler) || commonSampler ||
				std::find(readOnlyResources.begin(), readOnlyResources.end(), binding.Name) != readOnlyResources.end();

			if (parameter.texture) parameter.defaultValue = MaterialTexture{};
			else if (sampler) parameter.defaultValue = MaterialSampler::LinearWrap;

			resources.push_back(std::move(parameter));
		}
	}

	// 指定された項目を編集不可にする
	for (auto& buffer : buffers)
		for (auto& parameter : buffer.parameters)
			for (const auto& name : readOnlyParameters)
				if (name == parameter.name ||
					(name.ends_with("[*]") && parameter.name.starts_with(name.substr(0, name.size() - 2))))
					parameter.readOnly = true;
}
