#pragma once

namespace ImGui
{
	template <class T>
	class bynder_ptr;
}

namespace PropertyAccess
{
	template <class T>
	const T& GetValue(const T& value)
	{
		return value;
	}

	template <class T>
	const T& GetValue(const ImGui::bynder_ptr<T>& value)
	{
		return value.get();
	}
}

// 値の取得
#define GETTER(Member) \
	const auto& Get_##Member() const \
	{ \
		return PropertyAccess::GetValue(this->Member); \
	}

// スマートポインターが保持するポインターを取得する
#define GETTER_PTR(Member) \
	auto* Get_##Member() const \
	{ \
		return this->Member.get(); \
	}

// メンバーのアドレスを取得する
#define GETTER_ADDRESS(Member) \
	auto* Get_##Member() \
	{ \
		return &this->Member; \
	} \
	const auto* Get_##Member() const \
	{ \
		return &this->Member; \
	}

// 書き換え用の参照も取得する
#define GETTER_MUTABLE(Member) \
	GETTER(Member) \
	auto& Get_##Member() \
	{ \
		return this->Member; \
	}

#define GETTER_STATIC(Member) \
	static const auto& Get_##Member() \
	{ \
		return PropertyAccess::GetValue(Member); \
	}

// 入れ子のメンバーに取得名を付ける
#define GETTER_NAMED(Member, Name) \
	const auto& Get_##Name() const \
	{ \
		return PropertyAccess::GetValue(this->Member); \
	}

// 状態の取得
#define IS_NAMED(Member, Name) \
	bool Is_##Name() const \
	{ \
		return PropertyAccess::GetValue(this->Member); \
	}

#define IS(Member) IS_NAMED(Member, Member)

// 値の設定
#define SETTER(Member) \
	void Set_##Member(decltype(PropertyAccess::GetValue(Member)) value) \
	{ \
		this->Member = value; \
	}

// 値を調整してから設定する
#define SETTER_VALUE(Member, Expression) \
	SETTER_NAMED(Member, Member, Expression)

// 入れ子のメンバーに設定名を付ける
#define SETTER_NAMED(Member, Name, Expression) \
	void Set_##Name(std::remove_cvref_t<decltype(PropertyAccess::GetValue(Member))> value) \
	{ \
		this->Member = Expression; \
	}

// アクセサを生成しない
#define NONE(Member)

// メンバ宣言と公開アクセサの生成
#define PROPERTY(Type, Member, Access1, Access2, ...) \
private: \
	Type Member = __VA_ARGS__; \
public: \
	Access1(Member) \
	Access2(Member) \
private:
