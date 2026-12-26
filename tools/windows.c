#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include "viewer.h"
#include "render/renderer.h"

// Top-down 32-bit DIB. Reuse the same band callback as the physical panel.
static DWORD image[HEIGHT][WIDTH];
static Viewer viewer;
static Touch touch;
static void copy_band(int x, int y, int w, int h, const uint8_t *pixels) {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++, pixels += 3)
            image[y + j][x + i] = (pixels[0] << 16) | (pixels[1] << 8) | pixels[2];
    }
}
static void update(HWND window) {
    DWORD now = GetTickCount();
    int tilt = ((GetKeyState(VK_RIGHT) < 0) - (GetKeyState(VK_LEFT) < 0)) * 30000;
    int pitch = ((GetKeyState(VK_DOWN) < 0) - (GetKeyState(VK_UP) < 0)) * 30000;
    viewer_motion(&viewer, now, touch, (MotionInput){tilt, pitch, true});
    viewer_draw(&viewer, copy_band);
    InvalidateRect(window, NULL, FALSE);
}
static LRESULT CALLBACK events(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        viewer_init(&viewer, GetTickCount());
        SetTimer(window, 1, 50, NULL);
        update(window);
        return 0;
    case WM_TIMER:
        update(window);
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(window);
        touch = (Touch){true, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        update(window);
        return 0;
    case WM_MOUSEMOVE:
        if (touch.down) {
            touch.x = GET_X_LPARAM(lp);
            touch.y = GET_Y_LPARAM(lp);
            viewer_update(&viewer, GetTickCount(), touch, 0);
        }
        return 0;
    case WM_LBUTTONUP:
        touch = (Touch){true, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        viewer_update(&viewer, GetTickCount(), touch, 0);
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        touch.down = false;
        update(window);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)
            DestroyWindow(window);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        BITMAPINFO format = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                           .biWidth = WIDTH,
                                           .biHeight = -HEIGHT,
                                           .biPlanes = 1,
                                           .biBitCount = 32,
                                           .biCompression = BI_RGB}};
        SetDIBitsToDevice(dc, 0, 0, WIDTH, HEIGHT, 0, 0, 0, HEIGHT, image, &format, DIB_RGB_COLORS);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, msg, wp, lp);
    }
}
int WINAPI WinMain(HINSTANCE app, HINSTANCE previous, LPSTR args, int show) {
    (void)previous;
    (void)args;
    WNDCLASSW wc = {.lpfnWndProc = events,
                    .hInstance = app,
                    .lpszClassName = L"Showfish",
                    .hCursor = LoadCursor(NULL, IDC_HAND)};
    if (!RegisterClassW(&wc))
        return 1;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT bounds = {0, 0, WIDTH, HEIGHT};
    AdjustWindowRect(&bounds, style, FALSE);
    HWND window = CreateWindowW(wc.lpszClassName, L"Showfish", style, CW_USEDEFAULT, CW_USEDEFAULT,
                                bounds.right - bounds.left, bounds.bottom - bounds.top, NULL, NULL,
                                app, NULL);
    if (!window)
        return 2;
    ShowWindow(window, show);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
