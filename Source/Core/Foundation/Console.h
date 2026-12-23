#pragma once

#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

class Console
{
public:
	static void Initialize() noexcept;
	static void Shutdown();
	static bool RunViewer(const wchar_t* commandLine);

	static void Log(std::string_view message) noexcept { Write("main", LogType::Info, message); }
	static void Log(std::string_view tab, std::string_view message) noexcept { Write(tab, LogType::Info, message); }

	template <class... Args> requires (sizeof...(Args) > 0)
	static void Log(std::string_view tab, std::format_string<Args...> format, Args&&... args) noexcept
	{
		try { Write(tab, LogType::Info, std::format(format, std::forward<Args>(args)...)); }
		catch (...) { Write(tab, LogType::Error, "ログの書式設定に失敗しました"); }
	}

	static void LogError(std::string_view message) noexcept { Write("main", LogType::Error, message); }
	static void LogError(std::string_view tab, std::string_view message) noexcept { Write(tab, LogType::Error, message); }

	template <class... Args> requires (sizeof...(Args) > 0)
	static void LogError(std::string_view tab, std::format_string<Args...> format, Args&&... args) noexcept
	{
		try { Write(tab, LogType::Error, std::format(format, std::forward<Args>(args)...)); }
		catch (...) { Write(tab, LogType::Error, "ログの書式設定に失敗しました"); }
	}

	static void LogWarning(std::string_view message) noexcept { Write("main", LogType::Warning, message); }
	static void LogWarning(std::string_view tab, std::string_view message) noexcept { Write(tab, LogType::Warning, message); }

	template <class... Args> requires (sizeof...(Args) > 0)
	static void LogWarning(std::string_view tab, std::format_string<Args...> format, Args&&... args) noexcept
	{
		try { Write(tab, LogType::Warning, std::format(format, std::forward<Args>(args)...)); }
		catch (...) { Write(tab, LogType::Error, "ログの書式設定に失敗しました"); }
	}

	static void LogExtra(std::string_view message) noexcept { Write("main", LogType::Extra, message); }
	static void LogExtra(std::string_view tab, std::string_view message) noexcept { Write(tab, LogType::Extra, message); }

	template <class... Args> requires (sizeof...(Args) > 0)
	static void LogExtra(std::string_view tab, std::format_string<Args...> format, Args&&... args) noexcept
	{
		try { Write(tab, LogType::Extra, std::format(format, std::forward<Args>(args)...)); }
		catch (...) { Write(tab, LogType::Error, "ログの書式設定に失敗しました"); }
	}

	[[noreturn]] static void LogThrow(std::string_view message) { LogThrow("main", message); }
	[[noreturn]] static void LogThrow(std::string_view tab, std::string_view message)
	{
		LogError(tab, message);
		throw std::runtime_error(std::string(message));
	}

	template <class... Args> requires (sizeof...(Args) > 0)
	[[noreturn]] static void LogThrow(std::string_view tab, std::format_string<Args...> format, Args&&... args)
	{
		LogThrow(tab, std::format(format, std::forward<Args>(args)...));
	}

private:
	enum class LogType
	{
		Info,
		Warning,
		Error,
		Extra
	};

	static void Write(std::string_view tab, LogType type, std::string_view message) noexcept;
};
