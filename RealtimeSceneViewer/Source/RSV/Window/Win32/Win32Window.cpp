#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <glad/glad.h>
#include <RSV/Window/Window.h>
#include <stdexcept>

//For IMGUI
#include <RSV/ImGui/imgui.h>
#include <RSV/ImGui/imgui_impl_win32.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);

using namespace rsv;

using CreateContextAttribsFunction = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
using SwapIntervalFunction = BOOL(WINAPI*)(int);

constexpr int WGL_CONTEXT_MAJOR_VERSION_ARB = 0x2091;
constexpr int WGL_CONTEXT_MINOR_VERSION_ARB = 0x2092;
constexpr int WGL_CONTEXT_PROFILE_MASK_ARB = 0x9126;
constexpr int WGL_CONTEXT_CORE_PROFILE_BIT_ARB = 0x00000001;

static LRESULT CALLBACK WindowProcedure(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(handle, message, wParam, lParam))
	{
		return true;
	}

	switch (message)
	{
		case WM_CLOSE:
		{
			PostQuitMessage(0);
			return 0;
		}
		default: return DefWindowProcW(handle, message, wParam, lParam);
	}
}

rsv::Window::Window(i32 width, i32 height, const std::string& title)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	HINSTANCE instance = GetModuleHandleW(nullptr);

	static const ATOM windowClass = [instance]()
	{
		WNDCLASSEXW windowClassInfo{};
		windowClassInfo.cbSize = sizeof(WNDCLASSEXW);
		windowClassInfo.style = CS_OWNDC;
		windowClassInfo.lpfnWndProc = WindowProcedure;
		windowClassInfo.hInstance = instance;
		windowClassInfo.hCursor = LoadCursorW(nullptr, IDC_ARROW);
		windowClassInfo.lpszClassName = L"RealtimeSceneViewerWindow";
		return RegisterClassExW(&windowClassInfo);
	}();

	if (windowClass == 0)
	{
		throw std::runtime_error("Failed to register the window class");
	}

	RECT windowRect{ 0, 0, width, height };
	AdjustWindowRectExForDpi(&windowRect, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());

	i32 titleLength = MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, nullptr, 0);
	std::wstring wideTitle(titleLength, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, wideTitle.data(), titleLength);

	HWND handle = CreateWindowExW(0, MAKEINTATOM(windowClass), wideTitle.c_str(), WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, windowRect.right - windowRect.left, windowRect.bottom - windowRect.top,
		nullptr, nullptr, instance, nullptr);

	if (handle == nullptr)
	{
		throw std::runtime_error("Failed to create the window");
	}

	m_handle = handle;
	HDC deviceContext = GetDC(handle);
	m_deviceContext = deviceContext;

	PIXELFORMATDESCRIPTOR pixelFormat{};
	pixelFormat.nSize = sizeof(PIXELFORMATDESCRIPTOR);
	pixelFormat.nVersion = 1;
	pixelFormat.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pixelFormat.iPixelType = PFD_TYPE_RGBA;
	pixelFormat.cColorBits = 32;
	pixelFormat.cDepthBits = 24;
	pixelFormat.cStencilBits = 8;
	pixelFormat.iLayerType = PFD_MAIN_PLANE;

	i32 formatIndex = ChoosePixelFormat(deviceContext, &pixelFormat);
	if (formatIndex == 0 || !SetPixelFormat(deviceContext, formatIndex, &pixelFormat))
	{
		Destroy();
		throw std::runtime_error("Failed to set a pixel format for OpenGL");
	}

	HGLRC legacyContext = wglCreateContext(deviceContext);
	if (legacyContext == nullptr || !wglMakeCurrent(deviceContext, legacyContext))
	{
		if (legacyContext != nullptr)
		{
			wglDeleteContext(legacyContext);
		}
		Destroy();
		throw std::runtime_error("Failed to create an OpenGL context");
	}

	CreateContextAttribsFunction createContextAttribs = reinterpret_cast<CreateContextAttribsFunction>(wglGetProcAddress("wglCreateContextAttribsARB"));
	const i32 attributes[] =
	{
		WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
		WGL_CONTEXT_MINOR_VERSION_ARB, 3,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
		0
	};
	HGLRC renderContext = createContextAttribs != nullptr ? createContextAttribs(deviceContext, nullptr, attributes) : nullptr;

	wglMakeCurrent(nullptr, nullptr);
	wglDeleteContext(legacyContext);

	if (renderContext == nullptr)
	{
		Destroy();
		throw std::runtime_error("Failed to create an OpenGL 3.3 core context, OpenGL 3.3 might not be supported");
	}

	m_renderContext = renderContext;
	if (!wglMakeCurrent(deviceContext, renderContext))
	{
		Destroy();
		throw std::runtime_error("Failed to make the OpenGL context current");
	}

	if (!gladLoadGL())
	{
		Destroy();
		throw std::runtime_error("Failed to load OpenGL functions with GLAD");
	}

	SwapIntervalFunction swapInterval = reinterpret_cast<SwapIntervalFunction>(wglGetProcAddress("wglSwapIntervalEXT"));
	if (swapInterval != nullptr)
	{
		swapInterval(1);
	}

	UpdateSize();
}

void rsv::Window::Show()
{
	ShowWindow(static_cast<HWND>(m_handle), SW_SHOW);
}

bool rsv::Window::ShouldClose() const noexcept
{
	return m_shouldClose;
}

void rsv::Window::PollEvents()
{
	MSG message{};
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if (message.message == WM_QUIT)
		{
			m_shouldClose = true;
		}
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	UpdateSize();
}

void rsv::Window::SwapBuffers()
{
	::SwapBuffers(static_cast<HDC>(m_deviceContext));
}

i32 rsv::Window::GetWidth() const noexcept
{
	return m_width;
}

i32 rsv::Window::GetHeight() const noexcept
{
	return m_height;
}

f32 rsv::Window::GetAspectRatio() const noexcept
{
	return m_aspectRatio;
}

void* rsv::Window::GetHandle() const noexcept
{
	return m_handle;
}

rsv::Window::~Window()
{
	Destroy();
}

void rsv::Window::UpdateSize()
{
	RECT clientRect{};
	GetClientRect(static_cast<HWND>(m_handle), &clientRect);
	m_width = clientRect.right - clientRect.left;
	m_height = clientRect.bottom - clientRect.top;

	//Minimizing gives 0x0, keep the last ratio so the projection doesnt break
	if (m_width > 0 && m_height > 0)
	{
		m_aspectRatio = (f32)m_width / (f32)m_height;
	}
}

void rsv::Window::Destroy()
{
	if (m_renderContext != nullptr)
	{
		wglMakeCurrent(nullptr, nullptr);
		wglDeleteContext(static_cast<HGLRC>(m_renderContext));
		m_renderContext = nullptr;
	}

	if (m_deviceContext != nullptr)
	{
		ReleaseDC(static_cast<HWND>(m_handle), static_cast<HDC>(m_deviceContext));
		m_deviceContext = nullptr;
	}

	if (m_handle != nullptr)
	{
		DestroyWindow(static_cast<HWND>(m_handle));
		m_handle = nullptr;
	}
}
