#include <random>

#include "Framework.h"

namespace
{
	const LONG SCREEN_WIDTH = 1920;
	const LONG SCREEN_HEIGHT = 1080;

	LRESULT CALLBACK fnWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
	{
		Framework *f = reinterpret_cast<Framework*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

		return f ? f->HandleMessage(hwnd, msg, wparam, lparam) : DefWindowProc(hwnd, msg, wparam, lparam);
	}
}

INT WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev_instance, LPWSTR cmd_line, INT cmd_show)
{
	if (Console::RunViewer(cmd_line)) return 0;

	// カレントディレクトリを実行ファイルのあるディレクトリに変更
	wchar_t executablePath[MAX_PATH]{};
	if (!GetModuleFileNameW(nullptr, executablePath, _countof(executablePath))) return -1;

	SetCurrentDirectoryW(std::filesystem::path(executablePath).parent_path().c_str());

	// ランダムシードを初期化
	std::srand(std::random_device{}());


#if defined(DEBUG) || defined(_DEBUG)
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	//_CrtSetBreakAlloc(237);
#endif
	WNDCLASSEX wcex;
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = fnWndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = instance;
	wcex.hIcon = 0;
	wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = NULL;
	wcex.lpszClassName = _T("ApplicationWindow");
	wcex.hIconSm = 0;
	RegisterClassEx(&wcex);

	RECT rc = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
	AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

	HWND hWnd = CreateWindow(
		_T("ApplicationWindow"),
		_T(GAME_NAME),
		(WS_OVERLAPPEDWINDOW ^ WS_MAXIMIZEBOX ^ WS_THICKFRAME),
		0,
		0,
		rc.right - rc.left,
		rc.bottom - rc.top,
		NULL,
		NULL,
		instance,
		NULL);

	int result = 0;
	{
		Framework framework(hWnd, cmd_line);
		SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&framework));
		ShowWindow(hWnd, cmd_show);
		result = framework.Run();
	}
	SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
	if (IsWindow(hWnd)) DestroyWindow(hWnd);

	return result;
}
