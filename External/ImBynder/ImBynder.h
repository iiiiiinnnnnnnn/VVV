#pragma once

#include <memory>
#include <utility>
#include <string>
#include "ImBynderManager.h"
#include "ImBynderJson.h"

// json用の自動パースマクロ
// ※登録できるのは20個までなので、それを超える場合は自分でto_json, from_jsonを定義してください
#if 1

#define IMBYNDER_JSON_FIELD(member) \
    ImBynder::JsonManager::Field( \
        imbynderData, #member, imbynderObject.member);

// 各メンバにJSON変換処理を適用する
#define IMBYNDER_JSON_FIELDS_1(a) \
    IMBYNDER_JSON_FIELD(a)

#define IMBYNDER_JSON_FIELDS_2(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_1(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_3(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_2(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_4(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_3(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_5(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_4(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_6(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_5(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_7(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_6(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_8(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_7(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_9(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_8(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_10(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_9(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_11(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_10(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_12(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_11(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_13(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_12(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_14(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_13(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_15(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_14(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_16(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_15(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_17(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_16(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_18(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_17(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_19(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_18(__VA_ARGS__)

#define IMBYNDER_JSON_FIELDS_20(a, ...) \
    IMBYNDER_JSON_FIELD(a) IMBYNDER_JSON_FIELDS_19(__VA_ARGS__)

// 引数の個数に対応するマクロを選択する
#define IMBYNDER_JSON_SELECT( \
    _1,  _2,  _3,  _4,  _5, \
    _6,  _7,  _8,  _9,  _10, \
    _11, _12, _13, _14, _15, \
    _16, _17, _18, _19, _20, \
    NAME, ...) NAME

#define IMBYNDER_JSON_FIELDS(...) \
    IMBYNDER_JSON_SELECT( \
        __VA_ARGS__, \
        IMBYNDER_JSON_FIELDS_20, \
        IMBYNDER_JSON_FIELDS_19, \
        IMBYNDER_JSON_FIELDS_18, \
        IMBYNDER_JSON_FIELDS_17, \
        IMBYNDER_JSON_FIELDS_16, \
        IMBYNDER_JSON_FIELDS_15, \
        IMBYNDER_JSON_FIELDS_14, \
        IMBYNDER_JSON_FIELDS_13, \
        IMBYNDER_JSON_FIELDS_12, \
        IMBYNDER_JSON_FIELDS_11, \
        IMBYNDER_JSON_FIELDS_10, \
        IMBYNDER_JSON_FIELDS_9, \
        IMBYNDER_JSON_FIELDS_8, \
        IMBYNDER_JSON_FIELDS_7, \
        IMBYNDER_JSON_FIELDS_6, \
        IMBYNDER_JSON_FIELDS_5, \
        IMBYNDER_JSON_FIELDS_4, \
        IMBYNDER_JSON_FIELDS_3, \
        IMBYNDER_JSON_FIELDS_2, \
        IMBYNDER_JSON_FIELDS_1, \
        unused)(__VA_ARGS__)

// 指定されたメンバから保存・読み込み関数を生成する
#define DEFINE_JSON_SERIALIZATION(Type, ...) \
    friend void to_json( \
        nlohmann::json& imbynderData, \
        const Type& imbynderObject) \
    { \
        imbynderData = nlohmann::json::object(); \
        IMBYNDER_JSON_FIELDS(__VA_ARGS__) \
    } \
    friend void from_json( \
        const nlohmann::json& imbynderData, \
        Type& imbynderObject) \
    { \
        IMBYNDER_JSON_FIELDS(__VA_ARGS__) \
    }

#endif // IMBYNDER_JSON_MACRO

namespace ImGui
{
	template<class T>
	class bynder_ptr
	{
	public:
		bool editable = true;

		bynder_ptr(void* parentPtr, const std::string& name, T value, bool editable = true)
			: editable(editable), parentPtr(parentPtr), name(name), value(std::move(value))
		{
			ImBynder::Manager::Register(parentPtr, name, this->value, &this->editable);
		}

		~bynder_ptr()
		{
			ImBynder::Manager::Unregister(parentPtr, value);
		}

		bynder_ptr(const bynder_ptr&) = delete;
		bynder_ptr& operator=(const bynder_ptr&) = delete;
		bynder_ptr(bynder_ptr&&) = delete;
		bynder_ptr& operator=(bynder_ptr&&) = delete;

		bynder_ptr& operator=(T newValue)
		{
			value = std::move(newValue);
			return *this;
		}

		T& get() { return value; }
		const T& get() const { return value; }

	private:
		void* parentPtr;
		std::string name;
		T value;
	};

	template<class T>
	inline bynder_ptr<T> make_bynder(
		void* parentPtr, const std::string& name, T value, bool editable = true)
	{
		return bynder_ptr<T>(parentPtr, name, std::move(value), editable);
	}

	// 型が共存できない場合はこのようにオーバーロードを追加してください
	// (今回の競合：const char*, std::string, const wchar_t*, std::wstring)

	inline bynder_ptr<std::string> make_bynder(
		void* parentPtr,
		const std::string& name,
		const char* value,
		bool editable = true)
	{
		return bynder_ptr<std::string>(
			parentPtr,
			name,
			std::string(value),
			editable);
	}

	inline bynder_ptr<std::wstring> make_bynder(
		void* parentPtr,
		const std::string& name,
		const wchar_t* value,
		bool editable = true)
	{
		return bynder_ptr<std::wstring>(
			parentPtr,
			name,
			std::wstring(value),
			editable);
	}
}
