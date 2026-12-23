#include "vulkan_renderer.hpp"

#include <windows.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int kWidth = 640;
constexpr int kHeight = 480;

struct WindowOwner {
    HWND window = nullptr;
    ~WindowOwner() { if (window) DestroyWindow(window); }
};

struct Bitmap {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
};

Bitmap LoadResourceBitmap(HINSTANCE instance, WORD id) {
    HBITMAP bitmap = static_cast<HBITMAP>(LoadImageA(instance, MAKEINTRESOURCEA(id),
                                                      IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (!bitmap) throw std::runtime_error("Cannot load bitmap resource " + std::to_string(id));
    BITMAP dimensions{};
    if (GetObjectA(bitmap, sizeof(dimensions), &dimensions) != sizeof(dimensions) ||
        dimensions.bmWidth <= 0 || dimensions.bmHeight <= 0) {
        DeleteObject(bitmap);
        throw std::runtime_error("Invalid bitmap resource " + std::to_string(id));
    }
    Bitmap image;
    image.width = dimensions.bmWidth;
    image.height = dimensions.bmHeight;
    image.pixels.resize(static_cast<std::size_t>(image.width) * image.height);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = image.width;
    info.bmiHeader.biHeight = -image.height; // top-down rows
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    HDC dc = GetDC(nullptr);
    if (!dc) { DeleteObject(bitmap); throw std::runtime_error("Cannot acquire a bitmap conversion device context."); }
    const int rows = GetDIBits(dc, bitmap, 0, static_cast<UINT>(image.height),
                               image.pixels.data(), &info, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(bitmap);
    if (rows != image.height) throw std::runtime_error("Cannot decode bitmap resource " + std::to_string(id));
    return image;
}

void Draw(Bitmap& target, const Bitmap& source, int x, int y, int sourceHeight, bool colorKey) {
    if (sourceHeight <= 0 || sourceHeight > source.height) throw std::runtime_error("Invalid bitmap frame size.");
    const std::uint32_t transparent = source.pixels[0] & 0x00ffffffu;
    for (int sy = 0; sy < sourceHeight; ++sy) {
        const int dy = y + sy;
        if (dy < 0 || dy >= target.height) continue;
        for (int sx = 0; sx < source.width; ++sx) {
            const int dx = x + sx;
            if (dx < 0 || dx >= target.width) continue;
            const std::uint32_t pixel = source.pixels[static_cast<std::size_t>(sy) * source.width + sx];
            if (colorKey && (pixel & 0x00ffffffu) == transparent) continue;
            target.pixels[static_cast<std::size_t>(dy) * target.width + dx] = pixel | 0xff000000u;
        }
    }
}

Bitmap MakePreview(HINSTANCE instance) {
    Bitmap canvas{kWidth, kHeight, std::vector<std::uint32_t>(kWidth * kHeight, 0xff000000u)};
    const Bitmap tile = LoadResourceBitmap(instance, 0x1fc);
    for (int y = 0; y < kHeight; y += tile.height)
        for (int x = 0; x < kWidth; x += tile.width)
            Draw(canvas, tile, x, y, tile.height, false);
    const Bitmap logo = LoadResourceBitmap(instance, 0x1fa);
    Draw(canvas, logo, (kWidth - logo.width) / 2, 35, logo.height, true);
    const Bitmap copyright = LoadResourceBitmap(instance, 0xf8);
    Draw(canvas, copyright, (kWidth - copyright.width) / 2, 160, copyright.height, true);
    const WORD menuIds[] = {0x233, 0x232, 0xc9};
    int y = 330;
    for (WORD id : menuIds) {
        const Bitmap menu = LoadResourceBitmap(instance, id);
        const int frameHeight = menu.height / 2;
        Draw(canvas, menu, (kWidth - menu.width) / 2, y, frameHeight, true);
        y += frameHeight + 4;
    }
    return canvas;
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    switch (message) {
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) { PostQuitMessage(0); return 0; }
        break;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default: break;
    }
    return DefWindowProcA(window, message, w, l);
}
} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    try {
        WNDCLASSA cls{};
        cls.lpfnWndProc = WindowProcedure;
        cls.hInstance = instance;
        cls.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        cls.lpszClassName = "MageBrosVulkanProbe";
        if (!RegisterClassA(&cls)) throw std::runtime_error("Cannot register the Vulkan probe window.");
        RECT desired{0, 0, kWidth, kHeight};
        if (!AdjustWindowRect(&desired, WS_OVERLAPPEDWINDOW, FALSE))
            throw std::runtime_error("Cannot calculate the Vulkan probe window size.");
        HWND window = CreateWindowExA(0, cls.lpszClassName,
            "Mage Bros - Vulkan graphics probe (Esc to exit)", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, desired.right - desired.left, desired.bottom - desired.top,
            nullptr, nullptr, instance, nullptr);
        if (!window) throw std::runtime_error("Cannot create the Vulkan probe window.");
        WindowOwner windowOwner{window};
        const Bitmap preview = MakePreview(instance);
        magebros::vulkan::Renderer renderer;
        std::string error;
        if (!renderer.Initialize(instance, window, error)) throw std::runtime_error(error);
        ShowWindow(window, show);
        UpdateWindow(window);
        const magebros::vulkan::ImageView image{
            preview.pixels.data(), static_cast<std::uint32_t>(preview.width),
            static_cast<std::uint32_t>(preview.height), static_cast<std::uint32_t>(preview.width)};
        MSG msg{};
        while (msg.message != WM_QUIT) {
            if (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
                continue;
            }
            if (IsIconic(window)) { WaitMessage(); continue; }
            RECT client{};
            if (!GetClientRect(window, &client)) throw std::runtime_error("Cannot read the window dimensions.");
            const auto width = static_cast<std::uint32_t>(client.right - client.left);
            const auto height = static_cast<std::uint32_t>(client.bottom - client.top);
            if (!width || !height) { WaitMessage(); continue; }
            if (!renderer.Present(image, width, height, error)) throw std::runtime_error(error);
        }
        renderer.Shutdown();
        return static_cast<int>(msg.wParam);
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "Mage Bros Vulkan probe", MB_OK | MB_ICONERROR);
        return 1;
    }
}
