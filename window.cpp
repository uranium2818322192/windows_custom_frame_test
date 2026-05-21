#include "window.h"
#include "renderer.h"

#include <dwmapi.h>
#include <windowsx.h>

extern unsigned __int64 running;

namespace Window
{
	HWND handle;
	WNDCLASSEXW classEx;
	HICON icon;
	WINDOWPLACEMENT windowPlacement = { sizeof(WINDOWPLACEMENT) };

	unsigned int width = 0;
	unsigned int height = 0;

	unsigned int dpi;
	float dpiScaling;

	LRESULT CALLBACK procedure(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
}

LRESULT CALLBACK Window::procedure(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
		case WM_DPICHANGED:
		{
			dpi = HIWORD(wParam);
			dpiScaling = static_cast<float>(dpi) / static_cast<float>(USER_DEFAULT_SCREEN_DPI);

			RECT* newWindowSize = reinterpret_cast<RECT*>(lParam);
			SetWindowPos(hWnd,
						 nullptr,
						 newWindowSize->left,
						 newWindowSize->top,
						 newWindowSize->right - newWindowSize->left,
						 newWindowSize->bottom - newWindowSize->top,
						 SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
			return 0;
		}
		case WM_NCCALCSIZE:
		{
			if (wParam == TRUE)
			{
				NCCALCSIZE_PARAMS* calculationSizeParameters = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
				calculationSizeParameters->rgrc[1] = calculationSizeParameters->rgrc[0];
				return 0;
			}
			return DefWindowProcW(hWnd, message, wParam, lParam);
		}
		case WM_SIZE:
		{
			if (wParam != SIZE_MINIMIZED)
			{
				InterlockedExchange(&width, LOWORD(lParam));
				InterlockedExchange(&height, HIWORD(lParam));
				Renderer::resize(width, height);
				InvalidateRect(hWnd, nullptr, true);
			}
			return 0;
		}
		case WM_NCHITTEST:
		{
			int mousePositionX = GET_X_LPARAM(lParam);
			int mousePositionY = GET_Y_LPARAM(lParam);

			RECT windowRect;
			GetWindowRect(hWnd, &windowRect);

			int frameWidth = GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
			int frameHeight = GetSystemMetricsForDpi(SM_CYFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);

			int titleBarHeight = static_cast<int>(32 * (static_cast<float>(dpi) / 96.0f));

			bool isLeft		= mousePositionX >= windowRect.left		&& mousePositionX <  windowRect.left	+ frameWidth;
			bool isRight	= mousePositionX <  windowRect.right	&& mousePositionX >= windowRect.right	- frameWidth;
			bool isTop		= mousePositionY >= windowRect.top		&& mousePositionY <  windowRect.top		+ frameHeight;
			bool isBottom	= mousePositionY <  windowRect.bottom	&& mousePositionY >= windowRect.bottom	- frameHeight;

			if (isTop		&&	isLeft)		{ return HTTOPLEFT; }
			if (isTop		&&	isRight)	{ return HTTOPRIGHT; }
			if (isBottom	&&	isLeft)		{ return HTBOTTOMLEFT; }
			if (isBottom	&&	isRight)	{ return HTBOTTOMRIGHT; }

			if (isTop)		{ return HTTOP; }
			if (isBottom)	{ return HTBOTTOM; }
			if (isLeft)		{ return HTLEFT; }
			if (isRight)	{ return HTRIGHT; }

			if ((mousePositionY >= windowRect.top) && (mousePositionY < windowRect.top + titleBarHeight))
			{
				// TODO: check if window buttons are hovered and return HTCLIENT
				return HTCAPTION; 
			}

			return HTCLIENT;
		}
		case WM_PAINT:
		{
			PAINTSTRUCT paintStruct;
			BeginPaint(hWnd, &paintStruct);
			Renderer::update();
			EndPaint(hWnd, &paintStruct);
			DwmFlush();
			return 0;
		}
		case WM_ERASEBKGND:
		{
			return 1;
		}
		case WM_DESTROY:
		{
			PostQuitMessage(0);
			return 0;
		}
		case WM_CLOSE:
		{
			InterlockedExchange(&running, FALSE);
			DestroyWindow(hWnd);
			return 0;
		}
		default:
		{
			return DefWindowProcW(hWnd, message, wParam, lParam);
		}
	}
}

void Window::init(HINSTANCE hInstance)
{
	icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));

	classEx.cbSize = sizeof(WNDCLASSEX);
	classEx.style = CS_OWNDC;
	classEx.lpfnWndProc = procedure;
	classEx.cbClsExtra = 0;
	classEx.cbWndExtra = 0;
	classEx.hInstance = hInstance;
	classEx.hIcon = icon;
	classEx.hCursor = LoadCursorW(nullptr, IDI_APPLICATION);
	classEx.hbrBackground = nullptr;
	classEx.lpszMenuName = nullptr;
	classEx.lpszClassName = L"Window";
	classEx.hIconSm = icon;
	RegisterClassExW(&classEx);

	handle = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP,
							 classEx.lpszClassName,
							 L"Custom Frame Test",
							 WS_OVERLAPPEDWINDOW,
							 CW_USEDEFAULT,
							 CW_USEDEFAULT,
							 CW_USEDEFAULT,
							 CW_USEDEFAULT,
							 nullptr,
							 nullptr,
							 classEx.hInstance,
							 nullptr);

	MARGINS margins;
	margins.cxLeftWidth = 0;
    margins.cxRightWidth = 0;
    margins.cyTopHeight = 0;
    margins.cyBottomHeight = 0;
	DwmExtendFrameIntoClientArea(handle, &margins);

	SetWindowPos(handle,
				 HWND_TOP,
				 0, 0, 0, 0,
				 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

	ShowWindow(handle, SW_SHOW);
	UpdateWindow(handle);
	SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);

	dpi = GetDpiForWindow(handle);
	dpiScaling = static_cast<float>(dpi) / static_cast<float>(USER_DEFAULT_SCREEN_DPI);
}

void Window::update()
{
	MSG message;
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	Renderer::update();
}

void Window::cleanUp()
{
	DestroyIcon(icon);
	DestroyWindow(handle);
	UnregisterClassW(classEx.lpszClassName, classEx.hInstance);
}