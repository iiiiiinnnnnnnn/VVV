#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Foundation/Console.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <variant>
#include <vector>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>

#include "Resource/SerialArchive.h"
#include "Resource/Texture.h"

struct MaterialTexture
{
	std::string fileName;
	std::vector<uint8_t> dds;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
	bool assigned = false;

	MaterialTexture() = default;
	MaterialTexture(const std::shared_ptr<Texture>& texture)
	{
		if (!texture) return;
		view = texture->Get_shaderResourceView();
		assigned = true;
	}

	void Load(ID3D11Device* device, const std::filesystem::path& directory);
	std::vector<uint8_t> CaptureDDS() const;

	template <class Archive> void serialize(Archive& archive)
	{
		constexpr bool loading = [] {
			if constexpr (IsSerialArchive<Archive>) return std::is_same_v<Archive, SerialInputArchive>;
			else return Archive::is_loading::value;
		}();
		auto bytes = loading ? std::vector<uint8_t>{} : dds;
		if constexpr (!loading)
			if (bytes.empty() && view && fileName.empty() && assigned) bytes = CaptureDDS();
		archive(CEREAL_NVP(fileName), cereal::make_nvp("dds", bytes), CEREAL_NVP(assigned));
		if constexpr (loading)
		{
			dds = std::move(bytes);
			view.Reset();
		}
	}
};

enum class MaterialSampler : uint32_t
{
	LinearWrap,
	LinearClamp,
	PointWrap,
	PointClamp,
	AnisotropicWrap,
	PointWrapBaseLevel
};

inline constexpr std::array<const char*, 6> MaterialSamplerNames = {
	"Linear Wrap", "Linear Clamp", "Point Wrap", "Point Clamp", "Anisotropic Wrap", "Point Wrap (Mip 0)"};
inline constexpr std::array<const char*, 6> MaterialSamplerKeys = {
	"linearWrap", "linearClamp", "pointWrap", "pointClamp", "anisotropicWrap", "pointWrapBaseLevel"};

enum class VariableType : uint32_t
{
	Bool = 0,
	Int = 1,
	Float = 2,
	Vector2 = 3,
	Vector3 = 4,
	Vector4 = 5,
	Color = 6,
	String = 7,
	Matrix = 8,
	Texture = 9,
	UInt = 10,
	Sampler = 11
};

class MaterialMap
{
  public:
	using Value = std::variant<bool, int, float, Vector2, Vector3, Vector4, Color, std::string, Matrix, MaterialTexture,
		uint32_t, MaterialSampler>;

	template <class T> static VariableType TypeOf()
	{
		return static_cast<VariableType>(Value(T{}).index());
	}

	template <class T> const T* Find(const std::string& name) const
	{
		const auto found = values.find(name);
		return found == values.end() ? nullptr : std::get_if<T>(&found->second);
	}

	template <class T> const T* Find(const std::string& shaderName, const std::string& name) const
	{
		if (const auto* value = Find<T>(name)) return value;
		return Find<T>(MakeKey(shaderName, name));
	}

	template <class T> T& Get(const std::string& shaderName, const std::string& name, const T& defaultValue = T{})
	{
		if (const auto found = values.find(name); found != values.end())
			if (auto* value = std::get_if<T>(&found->second)) return *value;

		const auto found = values.try_emplace(MakeKey(shaderName, name), defaultValue).first;
		if (auto* value = std::get_if<T>(&found->second)) return *value;

		Console::LogThrow("マテリアルパラメーターの型が一致しません: " + name);
	}

	template <class T> T Get(const std::string& shaderName, const std::string& name, const T& defaultValue = T{}) const
	{
		const T* value = Find<T>(shaderName, name);

		return value ? *value : defaultValue;
	}

	template <class T> void Set(const std::string& name, const T& value)
	{
		values.insert_or_assign(name, Value(value));
	}

	void Set(const std::string& name, const std::shared_ptr<Texture>& texture)
	{
		Set(name, MaterialTexture(texture));
	}

	template <class T> void Set(const std::string& shaderName, const std::string& name, const T& value)
	{
		Set(MakeKey(shaderName, name), value);
	}

	MaterialTexture& GetTexture(const std::string& name)
	{
		const auto found = values.try_emplace(name, MaterialTexture{}).first;
		if (auto* texture = std::get_if<MaterialTexture>(&found->second)) return *texture;
		Console::LogThrow("マテリアルパラメーターがテクスチャではありません: " + name);
	}

	const MaterialTexture& GetTexture(const std::string& name) const
	{
		static const MaterialTexture empty;
		const auto* texture = Find<MaterialTexture>(name);
		return texture ? *texture : empty;
	}

	void LoadTextures(ID3D11Device* device, const std::filesystem::path& directory)
	{
		for (auto& [name, value] : values)
			if (auto* texture = std::get_if<MaterialTexture>(&value)) texture->Load(device, directory);
	}

	void ApplyDefaults(const MaterialMap& defaults)
	{
		for (const auto& [key, value] : defaults.values) values.try_emplace(key, value);
	}

	Value* FindValue(const std::string& name)
	{
		const auto found = values.find(name);
		return found == values.end() ? nullptr : &found->second;
	}

	const Value* FindValue(const std::string& name) const
	{
		const auto found = values.find(name);
		return found == values.end() ? nullptr : &found->second;
	}

	bool Erase(const std::string& name)
	{
		return values.erase(name) != 0;
	}
	GETTER(values)

	template <class Archive> void serialize(Archive& archive)
	{
		std::vector<Entry> entries;
		if constexpr (!IsLoading<Archive>())
		{
			entries.reserve(values.size());
			for (const auto& [key, value] : values)
			{
				const auto separator = key.find("::");
				const auto shaderName = separator == std::string::npos ? std::string{} : key.substr(0, separator);
				const auto name = separator == std::string::npos ? key : key.substr(separator + 2);
				const auto type = static_cast<VariableType>(value.index());
				auto& entry = entries.emplace_back(Entry{type, name, shaderName, value});
				const auto identity = std::to_string(shaderName.size()) + ":" + shaderName + ":" + name + ":" +
									  std::to_string(static_cast<uint32_t>(type));
				entry.serialIdentity = SerialNode::FieldId(identity.c_str());
			}
			std::sort(entries.begin(), entries.end(), [](const Entry& left, const Entry& right) {
				return std::tie(left.shaderName, left.name, left.type) <
					   std::tie(right.shaderName, right.name, right.type);
			});
		}
		archive(CEREAL_NVP(entries));
		if constexpr (IsLoading<Archive>())
		{
			decltype(values) loaded;
			for (auto& entry : entries)
				if (!loaded.emplace(MakeKey(entry.shaderName, entry.name), std::move(entry.value)).second)
					Console::LogThrow("マテリアルパラメーターが重複しています");
			values = std::move(loaded);
		}
	}

  private:
	static std::string MakeKey(const std::string& shaderName, const std::string& name)
	{
		return shaderName.empty() ? name : shaderName + "::" + name;
	}

	template <class Archive> static constexpr bool IsLoading()
	{
		if constexpr (IsSerialArchive<Archive>) return std::is_same_v<Archive, SerialInputArchive>;
		else return Archive::is_loading::value;
	}

	struct Entry
	{
		VariableType type = VariableType::Bool;
		std::string name;
		std::string shaderName;
		Value value = false;
		uint64_t serialIdentity = 0;

		template <class Archive> void serialize(Archive& archive)
		{
			archive(CEREAL_NVP(type), CEREAL_NVP(name), CEREAL_NVP(shaderName));
			if constexpr (IsLoading<Archive>())
			{
				switch (type)
				{
				case VariableType::Bool:
					value = false;
					break;
				case VariableType::Int:
					value = 0;
					break;
				case VariableType::Float:
					value = 0.0f;
					break;
				case VariableType::Vector2:
					value = Vector2{};
					break;
				case VariableType::Vector3:
					value = Vector3{};
					break;
				case VariableType::Vector4:
					value = Vector4{};
					break;
				case VariableType::Color:
					value = Color{};
					break;
				case VariableType::String:
					value = std::string{};
					break;
				case VariableType::Matrix:
					value = Matrix::Identity;
					break;
				case VariableType::Texture:
					value = MaterialTexture{};
					break;
				case VariableType::UInt:
					value = uint32_t{};
					break;
				case VariableType::Sampler:
					value = MaterialSampler::LinearWrap;
					break;
				default:
					Console::LogThrow("非対応のマテリアルパラメーター型です");
				}
			}
			std::visit([&](auto& stored) { archive(cereal::make_nvp("value", stored)); }, value);
		}
	};

	std::unordered_map<std::string, Value> values;
};
