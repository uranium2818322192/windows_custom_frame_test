#include "window.h"
#include "renderer.h"

unsigned __int64 running = TRUE;

int WINAPI wWinMain(HINSTANCE hInstance,
					HINSTANCE hPrevInstance,
					wchar_t* lpCmdLine,
					int nShowCmd)
{
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(lpCmdLine);
	UNREFERENCED_PARAMETER(nShowCmd);

	Window::init(hInstance);
	Renderer::init();

	while (InterlockedAnd(&running, TRUE)) { Window::update(); }

	Renderer::cleanUp();
	Window::cleanUp();

	return ERROR_SUCCESS;
}