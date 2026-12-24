#pragma once

#include "Core/Foundation/Console.h"

#include <cereal/cereal.hpp>
#include <cstring>

enum class SerialKind : uint32_t
{
	Object = 1,
	Array = 2,
	Bytes = 3,
	String = 4,
	Boolean = 5,
	Signed = 6,
	Unsigned = 7,
	Float = 8,
	Double = 9,
	Float2 = 10,
	Float3 = 11,
	Float4 = 12,
	Matrix = 13,
	UInt4 = 14,
	PackedArray = 15,
	Json = 16,
	Deleted = 0xFFFFFFFE
};

struct SerialNode
{
	uint64_t id = 0;
	std::string name;
	SerialKind kind = SerialKind::Object;
	std::vector<uint8_t> data;
	std::vector<SerialNode> children;
	bool understood = false;
	bool stableIdentity = false;
	bool deletionApplied = false; // 読込で削除を反映済みなら、通常編集による再追加を保存できる
	std::string error;

	static uint64_t FieldId(const char* name);
	static uint64_t NewIdentity();
	SerialNode* Find(uint64_t field);
	SerialNode& Field(const char* name);
	uint64_t ByteSize() const;
	void Delete();
	void MarkUnderstood();
};

class SerialDocument
{
public:
	SerialNode root;
	std::string type;
	static bool IsCurrent(std::istream& stream);
	void Load(std::istream& stream, const char* expectedType);
	void Save(const std::filesystem::path& path) const;
};

// Serial形式で保存するアセットの基底
class SerialAsset
{
public:
	SerialDocument& GetSerialDocument();

protected:
	explicit SerialAsset(const char* type) : serialType(type)
	{
	}
	SerialAsset(const SerialAsset&) = default;
	SerialAsset(SerialAsset&&) = default;
	SerialAsset& operator=(const SerialAsset&) = default;
	SerialAsset& operator=(SerialAsset&&) = default;
	virtual ~SerialAsset() = default;

	void LoadSerial(std::istream& stream);
	void SaveSerial(const std::filesystem::path& path);

	// 保存する中身は派生側で定義
	virtual void WriteSerial(SerialNode& root) = 0;
	virtual void ReadSerial(SerialNode& root) = 0;

private:
	const char* serialType;
	std::shared_ptr<SerialDocument> serialDocument;
};

// 旧形式(JSON)の値を読む
json ReadSerialJson(SerialNode& node);

class SerialData;
template <class T> void WriteSerialValue(SerialNode& node, T& value);
template <class T> void ReadSerialValue(SerialNode& node, T& value);

// SerialNodeの読み書き
class SerialData
{
public:
	enum class Mode
	{
		Read,
		Write,
	};

	SerialData(SerialNode& node, Mode mode) : node(node), mode(mode)
	{
		if (IsLoading()) node.understood = true;
	}
	bool IsLoading() const
	{
		return mode == Mode::Read;
	}
	template <class... T> void operator()(T&&... values)
	{
		(Process(std::forward<T>(values)), ...);
	}

private:
	template <class T> void Process(cereal::NameValuePair<T> value)
	{
		auto& mutableValue = const_cast<std::remove_const_t<std::remove_reference_t<T>>&>(value.value);
		if (IsLoading())
			Read(value.name, mutableValue);
		else
			Write(value.name, mutableValue);
	}
	template <class T> void Process(T&& value)
	{
		const auto name = "value" + std::to_string(position++);
		Process(cereal::make_nvp(name.c_str(), value));
	}
	template <class T> void Write(const char* name, T& value)
	{
		auto& field = node.Field(name);
		if ((field.kind == SerialKind::Deleted && !field.deletionApplied) || !field.error.empty()) return;
		WriteSerialValue(field, value);
	}
	template <class T> void Read(const char* name, T& value)
	{
		auto* field = node.Find(SerialNode::FieldId(name));
		if (!field) return;
		if (field->kind == SerialKind::Deleted)
		{
			field->understood = true;
			field->deletionApplied = true;
			return;
		}
		try
		{
			ReadSerialValue(*field, value);
		}
		catch (const std::exception& exception)
		{
			field->understood = false;
			field->error = exception.what();
		}
	}

	SerialNode& node;
	Mode mode;
	size_t position = 0;
};

template <class Archive> inline constexpr bool IsSerialData = std::is_same_v<Archive, SerialData>;

// cerealのアーカイブと共通の向き判定
template <class Archive> bool IsArchiveLoading(const Archive& archive)
{
	if constexpr (IsSerialData<Archive>)
		return archive.IsLoading();
	else
		return Archive::is_loading::value;
}

template <class T> struct SerialVector
{
	static constexpr bool enabled = false;
};
template <class T, class A> struct SerialVector<std::vector<T, A>>
{
	static constexpr bool enabled = true;
	using Element = T;
};

template <class T, bool = std::is_enum_v<T>> struct SerialNumberType
{
	using Type = T;
};
template <class T> struct SerialNumberType<T, true>
{
	using Type = std::underlying_type_t<T>;
};

template <class T> constexpr SerialKind SerialValueKind()
{
	if constexpr (std::is_same_v<T, bool>) return SerialKind::Boolean;
	else if constexpr (std::is_enum_v<T> || std::is_integral_v<T>)
		return std::is_unsigned_v<T> ? SerialKind::Unsigned : SerialKind::Signed;
	else if constexpr (std::is_same_v<T, float>) return SerialKind::Float;
	else if constexpr (std::is_floating_point_v<T>) return SerialKind::Double;
	else if constexpr (std::is_base_of_v<DirectX::XMFLOAT2, T>) return SerialKind::Float2;
	else if constexpr (std::is_base_of_v<DirectX::XMFLOAT3, T>) return SerialKind::Float3;
	else if constexpr (std::is_base_of_v<DirectX::XMFLOAT4, T>) return SerialKind::Float4;
	else if constexpr (std::is_base_of_v<DirectX::XMFLOAT4X4, T>) return SerialKind::Matrix;
	else if constexpr (std::is_same_v<T, DirectX::XMUINT4>) return SerialKind::UInt4;
	else if constexpr (std::is_same_v<T, std::string>) return SerialKind::String;
	else return SerialKind::Object;
}

template <class T> void WriteSerialValue(SerialNode& node, T& value)
{
	using U = std::remove_cv_t<T>;
	node.understood = true;
	node.deletionApplied = false;
	node.error.clear();
	if constexpr (SerialVector<U>::enabled)
	{
		using E = typename SerialVector<U>::Element;
		if constexpr (std::is_same_v<E, uint8_t>)
		{
			node.kind = SerialKind::Bytes;
			node.data.assign(value.begin(), value.end());
			node.children.clear();
		}
		else if constexpr (std::is_arithmetic_v<E> && !std::is_same_v<E, bool>)
		{
			node.kind = SerialKind::PackedArray;
			const uint32_t kind = static_cast<uint32_t>(SerialValueKind<E>());
			const uint32_t stride = sizeof(E);
			const uint64_t count = value.size();
			node.data.resize(16 + count * stride);
			std::memcpy(node.data.data(), &kind, 4);
			std::memcpy(node.data.data() + 4, &stride, 4);
			std::memcpy(node.data.data() + 8, &count, 8);
			if (count) std::memcpy(node.data.data() + 16, value.data(), count * stride);
			node.children.clear();
		}
		else
		{
			node.kind = SerialKind::Array;
			node.data.clear();
			auto previous = std::move(node.children);
			std::unordered_set<uint64_t> used;
			for (size_t i = 0; i < value.size(); ++i)
			{
				auto& element = value[i];
				uint64_t id = i + 1;
				if constexpr (requires { element.serialIdentity; })
				{
					if (!element.serialIdentity)
					{
						do
						{
							element.serialIdentity = SerialNode::NewIdentity();
						} while (std::any_of(previous.begin(), previous.end(),
							[&](const auto& item) { return item.id == element.serialIdentity; }));
					}
					id = element.serialIdentity;
				}
				auto old =
					std::find_if(previous.begin(), previous.end(), [&](const auto& child) { return child.id == id; });
				SerialNode child;
				if (old != previous.end()) child = *old;
				if (!used.insert(id).second)
				{
					do
					{
						id = SerialNode::NewIdentity();
					} while (used.contains(id) || std::any_of(previous.begin(), previous.end(),
													  [&](const auto& item) { return item.id == id; }));
					used.insert(id);
					if constexpr (requires { element.serialIdentity; }) element.serialIdentity = id;
				}
				child.id = id;
				if constexpr (requires { element.serialIdentity; }) child.stableIdentity = true;
				child.name = "[" + std::to_string(i) + "]";
				if constexpr (requires { element.name; }) child.name = element.name;
				if ((child.kind != SerialKind::Deleted || child.deletionApplied) && child.error.empty())
					WriteSerialValue(child, element);
				node.children.push_back(std::move(child));
			}
			for (auto& old : previous)
				if (!used.contains(old.id) && (!old.understood || old.kind == SerialKind::Deleted))
					node.children.push_back(std::move(old));
		}
	}
	else if constexpr (std::is_same_v<U, std::string>)
	{
		node.kind = SerialKind::String;
		node.data.assign(value.begin(), value.end());
		node.children.clear();
	}
	else if constexpr (SerialValueKind<U>() != SerialKind::Object)
	{
		node.kind = SerialValueKind<U>();
		node.children.clear();
		if constexpr (std::is_integral_v<U> || std::is_enum_v<U>)
		{
			const uint64_t bits = static_cast<uint64_t>(value);
			node.data.resize(sizeof(bits));
			std::memcpy(node.data.data(), &bits, sizeof(bits));
		}
		else
		{
			node.data.resize(sizeof(U));
			std::memcpy(node.data.data(), &value, sizeof(U));
		}
	}
	else
	{
		node.kind = SerialKind::Object;
		node.data.clear();
		SerialData archive(node, SerialData::Mode::Write);
		cereal::access::member_serialize(archive, value);
	}
}

template <class T> void ReadSerialValue(SerialNode& node, T& value)
{
	using U = std::remove_cv_t<T>;
	// 旧形式は値がJSON文字列、ベクトルや色がその配列
	if constexpr (!SerialVector<U>::enabled && requires(const json& source) { source.get<U>(); })
	{
		constexpr auto expected = SerialValueKind<U>();
		const bool isVector = expected == SerialKind::Float2 || expected == SerialKind::Float3 ||
							  expected == SerialKind::Float4;
		if (node.kind == SerialKind::Json || (isVector && node.kind == SerialKind::Array))
		{
			value = ReadSerialJson(node).template get<U>();
			node.understood = true;
			node.error.clear();
			return;
		}
	}
	if constexpr (SerialVector<U>::enabled)
	{
		using E = typename SerialVector<U>::Element;
		if constexpr (std::is_same_v<E, uint8_t>)
		{
			if (node.kind != SerialKind::Bytes) Console::LogThrow("バイト配列の型が一致しません");
			value.assign(node.data.begin(), node.data.end());
		}
		else if constexpr (std::is_arithmetic_v<E> && !std::is_same_v<E, bool>)
		{
			if (node.kind != SerialKind::PackedArray || node.data.size() < 16)
				Console::LogThrow("配列の型が一致しません");
			uint32_t kind, stride;
			uint64_t count;
			std::memcpy(&kind, node.data.data(), 4);
			std::memcpy(&stride, node.data.data() + 4, 4);
			std::memcpy(&count, node.data.data() + 8, 8);
			if (kind != static_cast<uint32_t>(SerialValueKind<E>()) || stride != sizeof(E) ||
				count != (node.data.size() - 16) / sizeof(E) || (node.data.size() - 16) % sizeof(E))
				Console::LogThrow("圧縮配列が不正です");
			value.resize(static_cast<size_t>(count));
			if (count) std::memcpy(value.data(), node.data.data() + 16, count * sizeof(E));
		}
		else
		{
			if (node.kind != SerialKind::Array) Console::LogThrow("配列の型が一致しません");
			value.clear();
			for (auto& child : node.children)
			{
				if (child.kind == SerialKind::Deleted)
				{
					child.understood = true;
					child.deletionApplied = true;
					continue;
				}
				E element{};
				try
				{
					ReadSerialValue(child, element);
					if constexpr (requires { element.serialIdentity; })
					{
						element.serialIdentity = child.id;
						child.stableIdentity = true;
					}
					value.push_back(std::move(element));
				}
				catch (const std::exception& exception)
				{
					child.understood = false;
					child.error = exception.what();
				}
			}
		}
	}
	else if constexpr (std::is_same_v<U, std::string>)
	{
		if (node.kind != SerialKind::String) Console::LogThrow("文字列の型が一致しません");
		value.assign(node.data.begin(), node.data.end());
	}
	else if constexpr (SerialValueKind<U>() != SerialKind::Object)
	{
		if (node.kind != SerialValueKind<U>()) Console::LogThrow("値の型が一致しません");
		if constexpr (std::is_integral_v<U> || std::is_enum_v<U>)
		{
			if (node.data.size() != 8) Console::LogThrow("整数のサイズが不正です");
			uint64_t bits;
			std::memcpy(&bits, node.data.data(), 8);
			using Number = typename SerialNumberType<U>::Type;
			if constexpr (std::is_unsigned_v<Number> || std::is_same_v<Number, bool>)
			{
				if (bits > static_cast<uint64_t>(std::numeric_limits<Number>::max()))
					Console::LogThrow("整数が対応範囲を超えています");
			}
			else
			{
				const auto number = static_cast<int64_t>(bits);
				if (number < std::numeric_limits<Number>::min() || number > std::numeric_limits<Number>::max())
					Console::LogThrow("整数が対応範囲を超えています");
			}
			value = static_cast<U>(bits);
		}
		else
		{
			if (node.data.size() != sizeof(U)) Console::LogThrow("値のサイズが不正です");
			std::memcpy(&value, node.data.data(), sizeof(U));
		}
	}
	else
	{
		if (node.kind != SerialKind::Object) Console::LogThrow("オブジェクトの型が一致しません");
		SerialData archive(node, SerialData::Mode::Read);
		cereal::access::member_serialize(archive, value);
	}
	node.understood = true;
	node.error.clear();
}
