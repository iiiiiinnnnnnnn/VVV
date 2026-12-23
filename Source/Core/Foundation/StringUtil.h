#pragma once

#include <cctype>
#include <cwctype>
#include <string>
#include <string_view>
#include <Windows.h>

namespace StringUtil
{
	/// <summary>
	/// UTF-8文字列をワイド文字列に変換する
	/// 変換に失敗した場合は、各バイトをそのままワイド文字に移す
	/// </summary>
	inline std::wstring ToWide(const std::string& text)
	{
		if (text.empty()) return {};

		const int sourceLength = static_cast<int>(text.size());
		const int length = MultiByteToWideChar(
			CP_UTF8, 0, text.data(), sourceLength, nullptr, 0);
		if (length <= 0)
		{
			return std::wstring(text.begin(), text.end());
		}

		std::wstring result(static_cast<size_t>(length), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, text.data(), sourceLength, result.data(), length);
		return result;
	}

	/// <summary>
	/// ワイド文字列を小文字に変換して返す
	/// </summary>
	inline std::wstring ToLower(std::wstring text)
	{
		for (wchar_t& character : text)
		{
			character = static_cast<wchar_t>(std::towlower(character));
		}
		return text;
	}

	/// <summary>
	/// ワイド文字列を大文字に変換して返す
	/// </summary>
	inline std::wstring ToUpper(std::wstring text)
	{
		for (wchar_t& character : text)
		{
			character = static_cast<wchar_t>(std::towupper(character));
		}
		return text;
	}

	/// <summary>
	/// 文字列を小文字に変換して返す
	/// UTF-8の日本語など、複数バイトからなる文字の変換には使用しない
	/// </summary>
	inline std::string ToLower(std::string text)
	{
		for (char& character : text)
		{
			const auto value = static_cast<unsigned char>(character);
			character = static_cast<char>(std::tolower(value));
		}
		return text;
	}

	/// <summary>
	/// 文字列を大文字に変換して返す
	/// UTF-8の日本語など、複数バイトからなる文字の変換には使用しない
	/// </summary>
	inline std::string ToUpper(std::string text)
	{
		for (char& character : text)
		{
			const auto value = static_cast<unsigned char>(character);
			character = static_cast<char>(std::toupper(value));
		}
		return text;
	}

	/// <summary>
	/// 大文字と小文字を区別せず、二つの文字列が一致するか調べる
	/// </summary>
	inline bool EqualsIgnoreCase(std::string_view left, std::string_view right)
	{
		if (left.size() != right.size()) return false;

		for (size_t i = 0; i < left.size(); ++i)
		{
			const auto a = static_cast<unsigned char>(left[i]);
			const auto b = static_cast<unsigned char>(right[i]);
			if (std::tolower(a) != std::tolower(b)) return false;
		}
		return true;
	}
}
