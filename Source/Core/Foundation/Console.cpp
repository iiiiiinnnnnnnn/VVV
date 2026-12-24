#include "Console.h"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <chrono>
#include <iomanip>
#include <Windows.h>

struct ConsoleTab
{
	HANDLE pipe = INVALID_HANDLE_VALUE;
	~ConsoleTab() { if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe); }
};

static std::mutex consoleMutex;
static std::map<std::string, std::unique_ptr<ConsoleTab>> consoleTabs;
static bool consoleStopped = true;
static bool consoleInitialized = false;
static unsigned int consoleTabId = 0;

static std::wstring ConsoleWide(std::string_view text)
{
	if (text.empty()) return {};

	const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
	std::wstring result(size, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);

	return result;
}

static bool StartConsoleProcess(std::wstring command, DWORD flags)
{
	STARTUPINFOW startup{};
	startup.cb = sizeof(startup);
	startup.dwFlags = STARTF_USESHOWWINDOW;
	startup.wShowWindow = SW_SHOWMAXIMIZED;

	PROCESS_INFORMATION process{};
	if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, flags, nullptr, nullptr, &startup, &process)) return false;

	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);

	return true;
}

static std::unique_ptr<ConsoleTab> OpenConsoleTab(std::string_view title)
{
	auto tab = std::make_unique<ConsoleTab>();
	const std::wstring pipeName = L"\\\\.\\pipe\\Engine.Console." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(++consoleTabId);
	tab->pipe = CreateNamedPipeW(pipeName.c_str(), PIPE_ACCESS_OUTBOUND | FILE_FLAG_OVERLAPPED,
		PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
		1, 65536, 65536, 0, nullptr);
	if (tab->pipe == INVALID_HANDLE_VALUE) return {};

	wchar_t executable[32768]{};
	if (!GetModuleFileNameW(nullptr, executable, _countof(executable))) return {};
	// タブ名に含まれる制御文字とコマンド用の記号を置き換える
	std::wstring safeTitle = ConsoleWide(title);
	for (auto& c : safeTitle)
	{
		if (c < L' ' || std::wstring_view(L"\"\\;&|<>%!^()").find(c) != std::wstring_view::npos) c = L'_';
	}

	const std::wstring viewer = L"\"" + std::wstring(executable) + L"\" --engine-console \"" + pipeName + L"\" \"" + safeTitle + L"\"";
	const std::wstring terminal = L"wt.exe --maximized -w EngineConsole-" + std::to_wstring(GetCurrentProcessId()) +
		L" new-tab --title \"" + safeTitle + L"\" --suppressApplicationTitle cmd.exe /d /s /c \"" + viewer + L"\"";
	if (!StartConsoleProcess(terminal, CREATE_NO_WINDOW) && !StartConsoleProcess(viewer, CREATE_NEW_CONSOLE)) return {};

	OVERLAPPED connection{};
	connection.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (!connection.hEvent) return {};

	bool connected = ConnectNamedPipe(tab->pipe, &connection) != FALSE;
	const DWORD error = connected ? ERROR_SUCCESS : GetLastError();
	if (error == ERROR_PIPE_CONNECTED) connected = true;
	else if (error == ERROR_IO_PENDING)
	{
		DWORD transferred = 0;
		connected = WaitForSingleObject(connection.hEvent, 5000) == WAIT_OBJECT_0 &&
			GetOverlappedResult(tab->pipe, &connection, &transferred, FALSE);
		if (!connected)
		{
			CancelIoEx(tab->pipe, &connection);
			GetOverlappedResult(tab->pipe, &connection, &transferred, TRUE);
		}
	}
	CloseHandle(connection.hEvent);

	return connected ? std::move(tab) : nullptr;
}

void Console::Initialize() noexcept
{
	{
		std::lock_guard lock(consoleMutex);
		if (consoleInitialized) return;

		consoleInitialized = true;
		try
		{
			auto main = OpenConsoleTab("main");
			if (!main) return;

			consoleTabs.emplace("main", std::move(main));
			consoleStopped = false;
		}
		catch (...)
		{
			consoleStopped = true;
			consoleTabs.clear();
			return;
		}
	}

	Log("コンソールを初期化しました");
}

void Console::Shutdown()
{
	std::lock_guard lock(consoleMutex);
	consoleStopped = true;
	consoleTabs.clear();
}

void Console::Write(std::string_view tab, LogType type, std::string_view message) noexcept
{
	try
	{
		std::lock_guard lock(consoleMutex);
		if (consoleStopped) return;

		if (tab.empty()) tab = "main";
		static constexpr std::array<const char*, 4> colors = {"\x1b[94m", "\x1b[93m", "\x1b[91m", "\x1b[95m"};
		static constexpr std::array<const char*, 4> names = {"情報", "警告", "エラー", "詳細"};

		const size_t index = static_cast<size_t>(type) < names.size() ? static_cast<size_t>(type) : 0;
		std::string text = std::string(colors[index]) + "[" + names[index] + "] " + std::string(message);
		while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
		text += "\x1b[0m\r\n";
		OutputDebugStringW(ConsoleWide(text).c_str());

		auto [found, inserted] = consoleTabs.try_emplace(std::string(tab));
		if (inserted) found->second = OpenConsoleTab(tab);
		if (!found->second)
		{
			consoleStopped = true;
			consoleTabs.clear();
			return;
		}

		HANDLE pipe = found->second->pipe;
		OVERLAPPED output{};
		output.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!output.hEvent)
		{
			consoleStopped = true;
			consoleTabs.clear();
			return;
		}

		size_t offset = 0;
		while (offset < text.size())
		{
			ResetEvent(output.hEvent);

			DWORD written = 0;
			const DWORD count = static_cast<DWORD>(std::min(text.size() - offset, size_t{65536}));
			bool success = WriteFile(pipe, text.data() + offset, count, &written, &output) != FALSE;
			if (!success && GetLastError() == ERROR_IO_PENDING)
			{
				success = WaitForSingleObject(output.hEvent, 1000) == WAIT_OBJECT_0 && GetOverlappedResult(pipe, &output, &written, FALSE);
				if (!success)
				{
					CancelIoEx(pipe, &output);
					GetOverlappedResult(pipe, &output, &written, TRUE);
				}
			}
			if (!success || !written)
			{
				consoleStopped = true;
				consoleTabs.clear();
				break;
			}
			offset += written;
		}
		CloseHandle(output.hEvent);
	}
	catch (...)
	{
		std::lock_guard lock(consoleMutex);
		consoleStopped = true;
		consoleTabs.clear();
	}
}

struct ConsolePlacement
{
	std::wstring title;
	DWORD gameProcessId = 0;
	HWND console = nullptr;
	HWND game = nullptr;
};

// 表示中のコンソールとゲームのウィンドウを探す
static BOOL CALLBACK FindPlacementWindows(HWND window, LPARAM parameter)
{
	auto& placement = *reinterpret_cast<ConsolePlacement*>(parameter);
	if (!IsWindowVisible(window)) return TRUE;

	wchar_t className[128]{};
	GetClassNameW(window, className, _countof(className));
	const std::wstring_view name = className;

	if (name == L"ApplicationWindow")
	{
		DWORD processId = 0;
		GetWindowThreadProcessId(window, &processId);
		if (processId == placement.gameProcessId) placement.game = window;
	}
	else if (name == L"CASCADIA_HOSTING_WINDOW_CLASS" || name == L"ConsoleWindowClass")
	{
		wchar_t windowTitle[1024]{};
		GetWindowTextW(window, windowTitle, _countof(windowTitle));
		if (windowTitle == placement.title) placement.console = window;
	}

	return TRUE;
}

// ゲームを最前面にして、コンソールはそのすぐ後ろ(起動前のウィンドウより手前)に置く
static void PlaceConsoleBehindGame(std::stop_token stop, ConsolePlacement placement)
{
	// 両方出てから約2秒は、後から出たコンソールに前を取られないように並べ直す
	for (int remaining = 20; remaining > 0 && !stop.stop_requested();)
	{
		placement.console = placement.game = nullptr;
		EnumWindows(FindPlacementWindows, reinterpret_cast<LPARAM>(&placement));

		if (placement.console && placement.game)
		{
			// 他のアプリに切り替えていたら奪わない
			if (GetForegroundWindow() == placement.console) SetForegroundWindow(placement.game);
			SetWindowPos(placement.console, placement.game, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			--remaining;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

bool Console::RunViewer(const wchar_t* commandLine)
{
	std::wistringstream arguments(commandLine ? commandLine : L"");
	std::wstring mode, pipeName, title;
	arguments >> mode;
	if (mode != L"--engine-console") return false;

	arguments >> std::quoted(pipeName, L'"', L'\0') >> std::quoted(title, L'"', L'\0');
	if (pipeName.empty()) return true;

	if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
	SetConsoleTitleW(title.c_str());
	// パイプ名の「Engine.Console.<PID>.<番号>」からゲームのプロセスを取る
	ConsolePlacement placement{title};
	const std::wstring_view prefix = L"Engine.Console.";
	if (const size_t found = pipeName.find(prefix); found != std::wstring::npos)
		placement.gameProcessId = std::wcstoul(pipeName.c_str() + found + prefix.size(), nullptr, 10);
	std::jthread startupPlacement(PlaceConsoleBehindGame, placement);

	SetConsoleOutputCP(CP_UTF8);

	const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD consoleMode = 0;
	if (GetConsoleMode(output, &consoleMode)) SetConsoleMode(output, consoleMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	HANDLE pipe = CreateFileW(pipeName.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (pipe == INVALID_HANDLE_VALUE && WaitNamedPipeW(pipeName.c_str(), 5000))
		pipe = CreateFileW(pipeName.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (pipe == INVALID_HANDLE_VALUE) return true;

	std::array<char, 4096> bytes{};

	DWORD count = 0;
	while (ReadFile(pipe, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) && count)
	{
		DWORD offset = 0;
		while (offset < count)
		{
			DWORD written = 0;
			if (!WriteFile(output, bytes.data() + offset, count - offset, &written, nullptr) || !written) break;
			offset += written;
		}
	}
	CloseHandle(pipe);
	const char ended[] = "\r\n切断されました。\r\n";

	DWORD written = 0;
	WriteFile(output, ended, sizeof(ended) - 1, &written, nullptr);
	wchar_t input[2]{};
	ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE), input, 1, &count, nullptr);

	return true;
}
