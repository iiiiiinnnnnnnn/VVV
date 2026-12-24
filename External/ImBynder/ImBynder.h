#pragma once

#include <memory>
#include <functional>
#include <format>
#include <concepts>
#include <cfloat>
#include <algorithm>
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
	// ImGui::bynder_bool flag{this, "操作/無敵", false, true, ImGui::FlagType::onoff};
	using FlagType = ImBynder::FlagType;

	template<class T>
	class bynder_ptr
	{
	public:
		bool editable = true;

		bynder_ptr(void* parentPtr, const std::string& name, T value, bool editable = true,
			FlagType type = FlagType::standard)
			: editable(editable), parentPtr(parentPtr), name(name), value(std::move(value))
		{
			ImBynder::Manager::Register(parentPtr, name, this->value, &this->editable, type);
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
		void* parentPtr, const std::string& name, T value, bool editable = true,
		FlagType type = FlagType::standard)
	{
		return bynder_ptr<T>(parentPtr, name, std::move(value), editable, type);
	}

	// ImGui::bynder_button reset{this, "操作/リセット", [this] { Reset(); }};
	class bynder_button
	{
	public:
		bool editable = true;

		bynder_button(void* parentPtr, const std::string& name, std::function<void()> onClick, bool editable = true)
			: editable(editable), parentPtr(parentPtr), onClick(std::move(onClick))
		{
			ImBynder::Manager::RegisterButton(parentPtr, name, this->onClick, &this->editable);
		}

		~bynder_button()
		{
			ImBynder::Manager::Unregister(parentPtr, onClick);
		}

		bynder_button(const bynder_button&) = delete;
		bynder_button& operator=(const bynder_button&) = delete;
		bynder_button(bynder_button&&) = delete;
		bynder_button& operator=(bynder_button&&) = delete;

	private:
		void* parentPtr;
		std::function<void()> onClick;
	};

	struct bynder_option
	{
		float speed = 0.0f; // 0なら自動
		float min = 0.0f; // minとmaxが両方0なら無制限
		float max = 0.0f;
		bool radian = false; // 値はラジアン、表示は度
	};

	// 保存せず今の値をそのまま出す 個体ごとの値はこっち
	// ImGui::bynder_view<float> view{this, "速さ", speed, true, ImGui::FlagType::standard, {.max = 10.0f}};
	template<class T>
	class bynder_view
	{
	public:
		bool editable = true;

		bynder_view(void* parentPtr, const std::string& name, T& value, bool editable = true,
			FlagType type = FlagType::standard, bynder_option option = {}, std::function<void()> onChange = {})
			: bynder_view(
				  parentPtr, name, std::function<T()>([&value] { return value; }),
				  std::function<void(const T&)>([&value, onChange = std::move(onChange)](const T& newValue) {
					  value = newValue;
					  if (onChange) onChange();
				  }),
				  editable, type, option)
		{
		}

		// 直接参照できない値は取得と設定の関数を渡す
		bynder_view(void* parentPtr, const std::string& name, std::function<T()> get,
			std::function<void(const T&)> set, bool editable = true, FlagType type = FlagType::standard,
			bynder_option option = {})
			: editable(editable), parentPtr(parentPtr), get(std::move(get)), set(std::move(set)), type(type),
			  option(option)
		{
			ImBynder::Manager::RegisterView(parentPtr, name, this, &Draw, &this->editable);
		}

		~bynder_view()
		{
			ImBynder::Manager::Unregister(parentPtr, *this);
		}

		bynder_view(const bynder_view&) = delete;
		bynder_view& operator=(const bynder_view&) = delete;
		bynder_view(bynder_view&&) = delete;
		bynder_view& operator=(bynder_view&&) = delete;

	private:
		static bool Draw(const char* name, void* ptr)
		{
			auto& self = *static_cast<bynder_view*>(ptr);
			T value = self.get();
			if (self.DrawWidget(name, value)) self.set(value);
			return false;
		}

		bool DrawWidget(const char* name, T& value) const
		{
			const ImGuiSliderFlags flags = option.min < option.max ? ImGuiSliderFlags_AlwaysClamp : 0;

			const float speed = option.speed > 0.0f ? option.speed : 0.1f;

			if constexpr (std::is_same_v<T, float>)
			{
				float shown = option.radian ? DirectX::XMConvertToDegrees(value) : value;
				if (!ImBynder::Draw::DrawFlag(name, shown, type, option.speed, option.min, option.max, flags))
					return false;
				value = option.radian ? DirectX::XMConvertToRadians(shown) : shown;
				return true;
			}
			else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, int>)
			{
				return ImBynder::Draw::DrawFlag(name, value, type, option.speed, option.min, option.max, flags);
			}
			else if constexpr (std::is_same_v<T, DirectX::SimpleMath::Vector2>)
			{
				return ImGui::DragFloat2(name, &value.x, speed, option.min, option.max, "%.3f", flags);
			}
			else if constexpr (std::is_same_v<T, DirectX::SimpleMath::Vector3>)
			{
				return ImGui::DragFloat3(name, &value.x, speed, option.min, option.max, "%.3f", flags);
			}
			else
			{
				return ImBynder::Draw::Draw(name, value);
			}
		}

		void* parentPtr;
		std::function<T()> get;
		std::function<void(const T&)> set;
		FlagType type;
		bynder_option option;
	};

	// 状態の表示だけ "名前: 値"
	class bynder_text
	{
	public:
		bynder_text(void* parentPtr, const std::string& name, std::function<std::string()> get)
			: parentPtr(parentPtr), get(std::move(get))
		{
			ImBynder::Manager::RegisterView(parentPtr, name, this, &Draw);
		}

		// boolを返すだけで はい/いいえ になる(FlagType::onoffでON/OFF)
		template<class Get>
			requires std::same_as<std::invoke_result_t<Get&>, bool>
		bynder_text(void* parentPtr, const std::string& name, Get get, FlagType type = FlagType::yesno)
			: bynder_text(parentPtr, name, std::function<std::string()>([get = std::move(get), type]() mutable {
				  if (type == FlagType::onoff) return std::string(get() ? "ON" : "OFF");
				  return std::string(get() ? "はい" : "いいえ");
			  }))
		{
		}

		// floatはFlagTypeの単位を付けて表示 percentは0~1を100倍
		template<class Get>
			requires std::same_as<std::invoke_result_t<Get&>, float>
		bynder_text(void* parentPtr, const std::string& name, Get get, FlagType type)
			: bynder_text(parentPtr, name, std::function<std::string()>([get = std::move(get), type]() mutable {
				  const float value = get();
				  switch (type)
				  {
				  case FlagType::_1_percent: return std::format("{:.0f}%", value * 100.0f);
				  case FlagType::_2_percent: return std::format("{:.1f}%", value * 100.0f);
				  case FlagType::seconds: return std::format("{:.2f} 秒", value);
				  case FlagType::degrees: return std::format("{:.1f} 度", value);
				  case FlagType::_1_seconds: return std::format("{:.0f} 秒", value);
				  case FlagType::_2_seconds: return std::format("{:.1f} 秒", value);
				  case FlagType::_1_degrees: return std::format("{:.0f} 度", value);
				  case FlagType::_2_degrees: return std::format("{:.1f} 度", value);
				  default: return std::format("{:.3f}", value);
				  }
			  }))
		{
		}

		~bynder_text()
		{
			ImBynder::Manager::Unregister(parentPtr, *this);
		}

		bynder_text(const bynder_text&) = delete;
		bynder_text& operator=(const bynder_text&) = delete;

	private:
		static bool Draw(const char* name, void* ptr)
		{
			const std::string text = static_cast<bynder_text*>(ptr)->get();
			ImGui::TextWrapped("%s: %s", name, text.c_str());
			return false;
		}

		void* parentPtr;
		std::function<std::string()> get;
	};

	// ツリーや中身が変わる一覧など、値1つで表せないものは描画ごと登録
	class bynder_custom
	{
	public:
		bynder_custom(void* parentPtr, const std::string& name, std::function<void()> draw)
			: parentPtr(parentPtr), draw(std::move(draw))
		{
			ImBynder::Manager::RegisterView(parentPtr, name, this, &Draw);
		}

		~bynder_custom()
		{
			ImBynder::Manager::Unregister(parentPtr, *this);
		}

		bynder_custom(const bynder_custom&) = delete;
		bynder_custom& operator=(const bynder_custom&) = delete;

	private:
		static bool Draw(const char*, void* ptr)
		{
			static_cast<bynder_custom*>(ptr)->draw();
			return false;
		}

		void* parentPtr;
		std::function<void()> draw;
	};

	// 短く書く用の別名 ImGui::bynder_float speed{this, "移動/速さ", 1.0f};
	using bynder_bool = bynder_ptr<bool>;
	using bynder_int = bynder_ptr<int>;
	using bynder_float = bynder_ptr<float>;
	using bynder_string = bynder_ptr<std::string>;
	using bynder_vector3 = bynder_ptr<DirectX::SimpleMath::Vector3>;
	using bynder_color = bynder_ptr<DirectX::SimpleMath::Color>;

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
