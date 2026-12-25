#include "MaterialManager.h"
#include "Core/Foundation/Console.h"

#include "Resource/ResourceManager.h"
#include "Resource/ResourcePath.h"
#include "Rendering/Core/Graphics.h"
#include "CommonBufferSlots.h"
#include "Rendering/Shader/LightData.h"
#include "Rendering/Shader/FogData.h"
#include "Rendering/Shader/TimeData.h"

namespace
{
	std::string ShaderKey(const std::string& path)
	{
		return CacheSettings::Key(path);
	}

	std::filesystem::path MaterialAssetPath(const std::filesystem::path& root, const std::string& value)
	{
		const auto relative = ResourcePath::Path(value);
		if (relative.empty() || relative.is_absolute()) Console::LogThrow("マテリアルのパスは相対パスで指定してください");

		const auto path = std::filesystem::weakly_canonical(root / relative);
		const auto local = path.lexically_relative(std::filesystem::weakly_canonical(root));
		if (local.empty() || local.is_absolute() || *local.begin() == ".." || path.extension() != ".vmat")
			Console::LogThrow("マテリアルのパスが不正です: " + value);
		return path;
	}

	// .vmatの値の変換
	const char* MaterialValueType(const MaterialMap::Value& value)
	{
		static constexpr const char* names[] = {"bool",	 "int",	   "float",	   "float2",  "float3", "float4",
												"color", "string", "float4x4", "texture", "uint",	"sampler"};
		return names[value.index()];
	}

	json MaterialValueToJson(const MaterialMap::Value& value)
	{
		return std::visit(
			[](const auto& stored) -> json {
				using T = std::decay_t<decltype(stored)>;
				if constexpr (std::is_same_v<T, Matrix>)
				{
					json result = json::array();
					for (const auto& row : stored.m)
						for (float element : row)
							result.push_back(element);
					return result;
				}
				else if constexpr (std::is_same_v<T, MaterialTexture>)
				{
					auto dds = stored.dds;
					if (dds.empty() && stored.assigned && stored.view) dds = stored.CaptureDDS();
					return json{{"path", stored.fileName}, {"dds", dds}, {"assigned", stored.assigned}};
				}
				else if constexpr (std::is_same_v<T, MaterialSampler>) return MaterialSamplerKeys.at(static_cast<size_t>(stored));
				else return stored;
			},
			value);
	}

	MaterialMap::Value MaterialValueFromJson(const std::string& type, const json& value)
	{
		if (type == "bool") return value.get<bool>();

		if (type == "int") return value.get<int>();

		if (type == "uint")
		{
			if (!value.is_number_unsigned() && (!value.is_number_integer() || value.get<int64_t>() < 0))
				Console::LogThrow("符号なしマテリアルパラメーターが不正です");
			const auto integer = value.get<uint64_t>();
			if (integer > std::numeric_limits<uint32_t>::max()) Console::LogThrow("符号なしマテリアルパラメーターが範囲外です");

			return static_cast<uint32_t>(integer);
		}
		if (type == "float") return value.get<float>();

		if (type == "string") return value.get<std::string>();

		if (type == "sampler")
		{
			const auto name = value.get<std::string>();
			for (size_t i = 0; i < MaterialSamplerKeys.size(); ++i)
				if (name == MaterialSamplerKeys[i]) return static_cast<MaterialSampler>(i);
			Console::LogThrow("マテリアルのサンプラーが不正です: " + name);
		}
		if (type == "texture")
		{
			MaterialTexture texture;
			texture.fileName = value.value("path", std::string{});
			texture.dds = value.value("dds", std::vector<uint8_t>{});
			texture.assigned = value.value("assigned", !texture.fileName.empty() || !texture.dds.empty());

			return texture;
		}
		const size_t size = type == "float2"						? 2
							: type == "float3"						? 3
							: (type == "float4" || type == "color") ? 4
							: type == "float4x4"					? 16
																	: 0;
		if (!size || !value.is_array() || value.size() != size)
			Console::LogThrow("マテリアルパラメーターの型またはサイズが不正です: " + type);

		float data[16]{};
		for (size_t i = 0; i < size; ++i)
			data[i] = value.at(i).get<float>();
		if (type == "float2") return Vector2(data);

		if (type == "float3") return Vector3(data);

		if (type == "float4") return Vector4(data);

		if (type == "color") return Color(data);

		return Matrix(data);
	}

	// 予約スロットの定数バッファがエンジンの定義と合うか
	void CheckReservedBuffers(const ShaderReflection& reflection)
	{
		static const std::map<uint32_t, std::pair<std::string, size_t>> layouts = {
			{COMMON_CAMERA_SLOT, {"Camera", sizeof(CameraData)}},
			{COMMON_LIGHT_SLOT, {"Light", sizeof(LightData)}},
			{COMMON_FOG_SLOT, {"Fog", sizeof(FogData)}},
			{COMMON_TIME_SLOT, {"Time", sizeof(TimeData)}},
			{COMMON_SKINNING_SLOT, {"SkinningData", sizeof(SkinningData)}},
			{COMMON_SHADOW_SLOT, {"ShadowData", sizeof(ShadowData)}}};

		for (const auto& buffer : reflection.Get_buffers())
		{
			const auto found = layouts.find(buffer.slot);
			if (found != layouts.end() && (buffer.name != found->second.first || buffer.size != found->second.second))
				Console::LogThrow("予約済み共通定数バッファがエンジンの定義と一致しません: " + buffer.name);
		}
	}

	// CSO1つとMaterialPipelines.jsonの設定からプログラムを作る
	std::shared_ptr<ShaderProgram> LoadShader(
		const std::filesystem::path& file, const std::string& path, const json& configuration)
	{
		const auto binary = BinaryFile::Read(file);
		if (!binary.Is_valid() || !binary.Get_size()) Console::LogThrow("CSOの読み込みに失敗しました");

		const auto& bytes = binary.Get_data();
		const auto text = [&](const char* name) { return configuration.value(name, std::string{}); };
		const auto names = [&](const char* name, const std::vector<std::string>& fallback = {}) {
			return configuration.value(name, fallback);
		};
		const auto table = [&](const char* name) {
			return configuration.value(name, std::unordered_map<std::string, std::string>{});
		};

		auto program = std::make_shared<ShaderProgram>();
		program->path = path;
		program->domain = configuration.value("domain", std::string{"Model"});
		if (program->domain != "Model" && program->domain != "Widget")
			Console::LogThrow("マテリアルシェーダーの用途はModelかWidgetで指定してください");

		program->reflection.Load(bytes, names("readOnlyBuffers", {"CbVibration"}), names("readOnlyResources"),
			names("readOnlyParameters"));
		CheckReservedBuffers(program->reflection);

		program->parameterProvider = text("parameterProvider");
		program->vertexPath = text("vertexShader");
		program->geometryPath = text("geometryShader");
		program->geometryCondition = text("geometryCondition");
		program->resourceAliases = table("resourceAliases");
		program->textureFlags = table("textureFlags");

		// 初期値
		const auto sampler = program->domain == "Widget" ? MaterialSampler::LinearClamp : MaterialSampler::LinearWrap;
		for (const auto& resource : program->reflection.Get_resources())
			if (resource.typeName == "Sampler" && !resource.readOnly) program->defaults.Set(resource.name, sampler);

		for (const auto& [name, value] : configuration.value("defaults", json::object()).items())
			program->defaults.Set(name, MaterialValueFromJson(value.at("type").get<std::string>(), value.at("value")));

		auto* device = Game::Graphics::Instance().GetDevice();
		for (const auto& [name, value] : configuration.value("fallbackTextures", json::object()).items())
		{
			MaterialTexture texture;
			texture.view = Texture(device, value.get<Color>()).Get_shaderResourceView();
			program->defaults.Set(name, texture);
		}
		program->InitializeGPU(device, bytes);

		return program;
	}

	// ステージ間で同名のパラメーターとリソースの型が揃っているか
	void CheckStageTypes(const ShaderProgram& program)
	{
		std::unordered_map<std::string, const ShaderReflection::Parameter*> types;
		for (const auto* stage : program.GetStages())
		{
			if (!stage) continue;

			for (const auto& buffer : stage->reflection.Get_buffers())
				for (const auto& parameter : buffer.parameters)
				{
					if (parameter.readOnly || parameter.hidden) continue;
					if (!parameter.defaultValue)
						Console::LogThrow("非対応のマテリアルパラメーター型です: " + parameter.name);

					const auto [entry, inserted] = types.emplace(parameter.name, &parameter);
					if (!inserted && !parameter.Accepts(*entry->second->defaultValue))
						Console::LogThrow("シェーダー間でパラメーターの型が異なります: " + parameter.name);
				}

			for (const auto& resource : stage->reflection.Get_resources())
			{
				if (!resource.texture && resource.typeName != "Sampler")
					Console::LogThrow("非対応のマテリアルシェーダーリソースです: " + resource.name);
				if (resource.readOnly || !resource.defaultValue) continue;

				const auto [entry, inserted] = types.emplace(resource.name, &resource);
				if (!inserted && (!resource.Accepts(*entry->second->defaultValue) ||
									 (resource.texture && entry->second->texture &&
										 resource.dimension != entry->second->dimension)))
					Console::LogThrow("シェーダー間でリソースの型が異なります: " + resource.name);
			}
		}
	}
}

void MaterialManager::Initialize()
{
	shaders.clear();
	materials.clear();
	errors.clear();
	sharedBuffers.clear();

	const auto root = ResourceManager::GetRuntimeResourceRoot();
	LoadShaders(root / "Shader");
	LinkPipelines();
	CollectSharedBuffers();
	LoadMaterials(root / "Material");
}

void MaterialManager::Report(const std::string& message)
{
	errors.push_back(message);
	Console::Log(message);
}

void MaterialManager::LoadShaders(const std::filesystem::path& shaderRoot)
{
	try
	{
		std::map<std::string, json> configurations;
		std::ifstream input(shaderRoot / "MaterialPipelines.json", std::ios::binary);
		if (input)
		{
			const auto document = json::parse(input);
			if (document.at("version").get<int>() != 1)
				Console::LogThrow("非対応のマテリアルシェーダー設定バージョンです");

			for (const auto& [path, configuration] : document.at("shaders").items())
				configurations.emplace(ShaderKey(path), configuration);
		}

		for (const auto& file : std::filesystem::directory_iterator(shaderRoot))
		{
			if (!file.is_regular_file() || ShaderKey(ResourcePath::Text(file.path().extension())) != ".cso") continue;

			const auto path = ResourcePath::Text(file.path().lexically_relative(shaderRoot));
			const auto found = configurations.find(ShaderKey(path));
			const json configuration = found == configurations.end() ? json::object() : found->second;
			try
			{
				shaders.emplace(ShaderKey(path), LoadShader(file.path(), path, configuration));
			}
			catch (const std::exception& error)
			{
				Report(path + ": " + error.what());
			}
		}
	}
	catch (const std::exception& error)
	{
		Report(error.what());
	}
}

// PSにVSとGSを組み合わせる
void MaterialManager::LinkPipelines()
{
	auto* device = Game::Graphics::Instance().GetDevice();
	for (auto& [key, program] : shaders)
	{
		if (program->reflection.Get_stage() != D3D11_SHVER_PIXEL_SHADER) continue;

		try
		{
			if (program->vertexPath.empty())
				program->vertexPath = program->domain == "Model" ? "PBRVS.cso" : "BaseWidgetVS.cso";
			program->vertex = FindShader(program->vertexPath);
			if (!program->vertex || program->vertex->reflection.Get_stage() != D3D11_SHVER_VERTEX_SHADER)
				Console::LogThrow("リフレクション対象の頂点シェーダーが利用できません: " + program->vertexPath);

			program->vertex->CreateInputLayout(device, program->domain);
			const ShaderReflection* previous = &program->vertex->reflection;
			if (!program->geometryPath.empty())
			{
				program->geometry = FindShader(program->geometryPath);
				if (!program->geometry || program->geometry->reflection.Get_stage() != D3D11_SHVER_GEOMETRY_SHADER ||
					!program->geometry->reflection.AcceptsInputFrom(*previous))
					Console::LogThrow("GSとVSの入出力が一致しません");
				if (!program->geometryCondition.empty() && !program->reflection.AcceptsInputFrom(*previous))
					Console::LogThrow("GSを無効にする場合はPSがVSの出力にも対応する必要があります");

				previous = &program->geometry->reflection;
			}
			if (!program->reflection.AcceptsInputFrom(*previous))
				Console::LogThrow("PSの入力が前段の出力と一致しません");

			CheckStageTypes(*program);
		}
		catch (const std::exception& error)
		{
			program->vertex.reset();
			program->geometry.reset();
			program->pipelineError = error.what();
			Report(program->path + ": " + program->pipelineError);
		}
	}
}

// 読み取り専用の共通定数バッファをスロットごとにまとめる
void MaterialManager::CollectSharedBuffers()
{
	std::map<uint32_t, ShaderReflection::ConstantBuffer> common;
	for (const auto& [key, program] : shaders)
		for (const auto& buffer : program->reflection.Get_buffers())
		{
			if (!buffer.readOnly || buffer.slot < COMMON_CAMERA_SLOT || buffer.slot > COMMON_SHADOW_SLOT) continue;

			auto [entry, inserted] = common.try_emplace(buffer.slot, buffer);
			if (inserted) continue;

			auto& merged = entry->second;
			if (merged.name != buffer.name || merged.size != buffer.size)
			{
				Report(key + ": shared constant buffer layout mismatch: " + buffer.name);
				continue;
			}
			for (const auto& parameter : buffer.parameters)
				if (std::none_of(merged.parameters.begin(), merged.parameters.end(),
						[&](const auto& previous) { return previous.name == parameter.name; }))
					merged.parameters.push_back(parameter);
		}

	for (auto& [slot, buffer] : common)
		sharedBuffers.push_back(std::move(buffer));
}

void MaterialManager::LoadMaterials(const std::filesystem::path& materialRoot)
{
	if (!std::filesystem::exists(materialRoot)) return;

	for (const auto& file : std::filesystem::recursive_directory_iterator(materialRoot))
	{
		if (!file.is_regular_file() || file.path().extension() != ".vmat") continue;

		try
		{
			Load(ResourcePath::Text(file.path().lexically_relative(materialRoot)));
		}
		catch (const std::exception& error)
		{
			Report(ResourcePath::Text(file.path()) + ": " + error.what());
		}
	}
}

std::shared_ptr<ShaderProgram> MaterialManager::FindShader(const std::string& path) const
{
	const auto relative = ResourcePath::Path(path);
	if (relative.is_absolute()) return {};

	for (const auto& part : relative)
		if (part == "..") return {};
	const auto found = shaders.find(ShaderKey(path));

	return found == shaders.end() ? nullptr : found->second;
}

void MaterialManager::InitializeMaterial(Material& material) const
{
	if (material.shaderPath.empty()) material.shaderPath = "PBRPS.cso";
	material.shader = FindShader(material.shaderPath);
	if (!material.shader) return;

	material.shaderPath = material.shader->path;

	const auto& defaults = material.shader->defaults;
	const auto initialize = [&](const ShaderReflection::Parameter& parameter) {
		if (parameter.readOnly || parameter.hidden || !parameter.defaultValue || material.parameters.FindValue(parameter.name)) return;

		const auto* value = defaults.FindValue(parameter.name);
		material.parameters.Set(parameter.name, value && parameter.Accepts(*value) ? *value : *parameter.defaultValue);
	};
	for (const auto* parameter : material.shader->Get_parameters())
		initialize(*parameter);
}

size_t MaterialManager::RemoveInvalidParameters(Material& material) const
{
	if (!material.shader) return 0;

	std::map<std::string, const ShaderReflection::Parameter*> valid;
	for (const auto* parameter : material.shader->Get_parameters())
		valid.emplace(parameter->name, parameter);
	std::vector<std::string> removed;
	for (const auto& [name, value] : material.parameters.Get_values())
	{
		const auto found = valid.find(name);
		if (found == valid.end() || !found->second->Accepts(value)) removed.push_back(name);
	}
	for (const auto& name : removed)
		material.parameters.Erase(name);
	InitializeMaterial(material);

	return removed.size();
}

std::shared_ptr<Material> MaterialManager::Load(const std::string& path)
{
	const auto root = ResourceManager::GetRuntimeResourceRoot() / "Material";
	const auto file = MaterialAssetPath(root, path);
	std::ifstream input(file, std::ios::binary);
	if (!input) Console::LogThrow("マテリアルのオープンに失敗しました: " + path);

	const auto document = json::parse(input);
	if (document.at("version").get<int>() != 1) Console::LogThrow("非対応の.vmatバージョンです");

	auto material = std::make_shared<Material>();
	material->assetPath = ResourcePath::Text(file.lexically_relative(root));
	material->name = document.value("name", ResourcePath::Text(file.stem()));
	material->shaderPath = document.at("shader").get<std::string>();

	const auto shaderPath = ResourcePath::Path(material->shaderPath);
	if (shaderPath.is_absolute() || shaderPath.extension() != ".cso")
		Console::LogThrow("シェーダーのパスはResources/Shaderからの相対パスで指定してください");
	for (const auto& part : shaderPath)
		if (part == ".." || part == "Resources") Console::LogThrow("マテリアルシェーダーのパスが不正です");
	material->alphaCutoff = document.value("alphaCutoff", 0.5f);

	const int mode = document.value("alphaMode", 0);
	if (mode < 0 || mode > 2) Console::LogThrow("マテリアルのアルファモードが不正です");

	material->alphaMode = static_cast<AlphaMode>(mode);
	for (const auto& [name, parameter] : document.at("parameters").items())
		material->parameters.Set(name, MaterialValueFromJson(parameter.at("type").get<std::string>(), parameter.at("value")));
	InitializeMaterial(*material);
	if (!material->shader)
		Console::LogThrow("マテリアルシェーダーが未検出・無効、またはリフレクションに失敗しました: " + material->shaderPath);
	if (!material->shader->IsDrawable())
		Console::LogThrow("マテリアルには有効なModel/WidgetのPS構成が必要です: " + material->shaderPath + ": " +
								 material->shader->pipelineError);
	material->parameters.LoadTextures(Game::Graphics::Instance().GetDevice(), root.parent_path());
	materials.insert_or_assign(material->assetPath, material);

	return material;
}

void MaterialManager::Save(Material& material, const std::string& path)
{
	InitializeMaterial(material);
	if (!material.shader || !material.shader->IsDrawable())
		Console::LogThrow("保存前に有効なModel/Widgetシェーダー構成を選択してください");
	const auto root = ResourceManager::GetResourceRoot() / "Material";
	const auto destination = MaterialAssetPath(root, path);
	json parameters = json::object();
	std::map<std::string, MaterialMap::Value> ordered(material.parameters.Get_values().begin(), material.parameters.Get_values().end());
	for (const auto& [name, value] : ordered)
		parameters[name] = {{"type", MaterialValueType(value)}, {"value", MaterialValueToJson(value)}};
	const json document = {{"version", 1},
						   {"name", material.name},
						   {"shader", material.shaderPath},
						   {"alphaMode", static_cast<int>(material.alphaMode)},
						   {"alphaCutoff", material.alphaCutoff},
						   {"parameters", parameters}};
	ResourceManager::Instance().SaveResourceFile(destination, [&](const std::filesystem::path& temporary) {
		std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
		output << document.dump(2) << '\n';
		output.close();
		if (!output) Console::LogThrow("マテリアルの保存に失敗しました");
	});
	material.assetPath = ResourcePath::Text(destination.lexically_relative(root));
	materials.insert_or_assign(material.assetPath, std::make_shared<Material>(material));
}

void MaterialManager::SetCommonBuffer(uint32_t slot, const void* data, size_t size)
{
	std::scoped_lock lock(commonMutex);

	auto& bytes = commonBuffers[slot];
	bytes.resize(size);
	std::memcpy(bytes.data(), data, size);
}

std::optional<MaterialMap::Value> MaterialManager::ReadCommonParameter(const ShaderReflection::Parameter& parameter) const
{
	std::scoped_lock lock(commonMutex);

	const auto found = commonBuffers.find(parameter.slot);

	return found == commonBuffers.end() ? std::nullopt : parameter.Read(found->second);
}
