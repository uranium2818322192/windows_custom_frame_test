#pragma once

#include <windows.h>

namespace Window
{
	extern HWND handle;
	extern unsigned int width;
	extern unsigned int height;

	void init(HINSTANCE hInstance);
	void update();
	void cleanUp();
}