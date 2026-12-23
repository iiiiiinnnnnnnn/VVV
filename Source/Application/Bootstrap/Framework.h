#pragma once

#include "Application/Time/Clock.h"

class Framework
{
  public:
	Framework(HWND hWnd, const wchar_t* commandLine = L"");
	~Framework();

  private:
	void Update(float elapsedTime);
	void Render(float elapsedTime);

  public:
	int Run();
	LRESULT CALLBACK HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

  private:
	const HWND hWnd;
	Stopwatch timer;
};
