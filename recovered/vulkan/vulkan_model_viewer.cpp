#include "vulkan_renderer.hpp"
#include "x_model.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int kWidth = 800;
constexpr int kHeight = 600;
constexpr const char* kClassName = "MageBrosVulkanModelViewer";

struct WindowOwner {
    HWND window = nullptr;
    ~WindowOwner() { if (window && IsWindow(window)) DestroyWindow(window); }
};
struct State {
    int modelStep = 0;
    float angle = 0.0f;
};
struct Resources {
    std::vector<WORD> ids;
    bool failed = false;
};

std::string_view ModelResource(HINSTANCE instance, WORD id) {
    const HRSRC resource = FindResourceA(instance, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(10));
    if (!resource) throw std::runtime_error("Cannot find model resource " + std::to_string(id));
    const DWORD bytes = SizeofResource(instance, resource);
    const HGLOBAL loaded = LoadResource(instance, resource);
    const void* data = loaded ? LockResource(loaded) : nullptr;
    if (!data || !bytes) throw std::runtime_error("Cannot load model resource " + std::to_string(id));
    return {static_cast<const char*>(data), static_cast<std::size_t>(bytes)};
}

BOOL CALLBACK CollectModels(HMODULE module, LPCSTR, LPSTR name, LONG_PTR parameter) {
    auto* resources = reinterpret_cast<Resources*>(parameter);
    try {
        if (!IS_INTRESOURCE(name)) return TRUE;
        const HRSRC resource = FindResourceA(module, name, MAKEINTRESOURCEA(10));
        if (!resource || SizeofResource(module, resource) < 16) return TRUE;
        const HGLOBAL loaded = LoadResource(module, resource);
        const void* data = loaded ? LockResource(loaded) : nullptr;
        if (!data || std::memcmp(data, "xof 0303txt 0032", 16) != 0) return TRUE;
        const WORD id = static_cast<WORD>(reinterpret_cast<ULONG_PTR>(name));
        resources->ids.push_back(id);
        return TRUE;
    } catch (...) {
        resources->failed = true;
        return FALSE;
    }
}

std::vector<std::uint32_t> ReadShader(const wchar_t* fileName) {
    std::vector<wchar_t> executable(32768, L'\0');
    const DWORD count = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!count || count >= executable.size()) throw std::runtime_error("Cannot locate executable directory.");
    const auto path = std::filesystem::path(std::wstring(executable.data(), count)).parent_path() / fileName;
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("Shader file missing next to executable. Rebuild the ModelViewer target.");
    const auto length = input.tellg();
    if (length <= 0 || length > 1024 * 1024 || static_cast<std::size_t>(length) % 4)
        throw std::runtime_error("Shader file has invalid size.");
    std::vector<std::uint32_t> words(static_cast<std::size_t>(length) / 4);
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(length)))
        throw std::runtime_error("Cannot read shader file.");
    return words;
}

magebros::vulkan::RenderModel ReadModel(HINSTANCE instance, WORD id) {
    magebros::vulkan::Model source;
    magebros::vulkan::RenderModel model;
    std::string error;
    if (!magebros::vulkan::ParseTextModel(ModelResource(instance, id), source, error) ||
        !magebros::vulkan::BuildRenderModel(source, model, error))
        throw std::runtime_error("Model resource " + std::to_string(id) + ": " + error);
    return model;
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    State* state = reinterpret_cast<State*>(GetWindowLongPtrA(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* info = reinterpret_cast<CREATESTRUCTA*>(l);
        state = static_cast<State*>(info->lpCreateParams);
        SetWindowLongPtrA(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    if (state && message == WM_KEYDOWN) {
        switch (w) {
        case VK_ESCAPE: PostQuitMessage(0); return 0;
        case VK_UP: ++state->modelStep; return 0;
        case VK_DOWN: --state->modelStep; return 0;
        case VK_LEFT: state->angle -= 0.12f; return 0;
        case VK_RIGHT: state->angle += 0.12f; return 0;
        case VK_HOME: state->angle = 0.0f; return 0;
        }
    }
    if (message == WM_CLOSE || message == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(window, message, w, l);
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    try {
        Resources resources;
        if (!EnumResourceNamesA(instance, MAKEINTRESOURCEA(10), CollectModels,
                                reinterpret_cast<LONG_PTR>(&resources)) || resources.failed || resources.ids.empty())
            throw std::runtime_error("No game .x model resources found.");
        std::sort(resources.ids.begin(), resources.ids.end());
        auto found = std::find(resources.ids.begin(), resources.ids.end(), static_cast<WORD>(0x163));
        std::size_t current = found == resources.ids.end() ? 0 : static_cast<std::size_t>(found - resources.ids.begin());
        const auto vertexShader = ReadShader(L"model.vert.spv");
        const auto fragmentShader = ReadShader(L"model.frag.spv");
        State state;
        WNDCLASSA cls{};
        cls.lpfnWndProc = WindowProcedure;
        cls.hInstance = instance;
        cls.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        cls.lpszClassName = kClassName;
        if (!RegisterClassA(&cls)) throw std::runtime_error("Cannot register the model viewer window.");
        RECT size{0, 0, kWidth, kHeight};
        if (!AdjustWindowRect(&size, WS_OVERLAPPEDWINDOW, FALSE)) throw std::runtime_error("Cannot size window.");
        HWND window = CreateWindowExA(0, kClassName, "Mage Bros - Vulkan 3D model viewer", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, size.right-size.left, size.bottom-size.top,
            nullptr, nullptr, instance, &state);
        if (!window) throw std::runtime_error("Cannot create the model viewer window.");
        WindowOwner owner{window};
        magebros::vulkan::Renderer renderer;
        std::string error;
        if (!renderer.Initialize(instance, window, error)) throw std::runtime_error(error);
        const auto select = [&] {
            auto model = ReadModel(instance, resources.ids[current]);
            if (!renderer.SetModel(model, vertexShader, fragmentShader, error)) throw std::runtime_error(error);
            const auto title = std::string("Mage Bros - Vulkan 3D model ") + std::to_string(resources.ids[current]) +
                " | Up/Down: model  Left/Right: rotate  Esc: exit";
            SetWindowTextA(window, title.c_str());
        };
        select();
        ShowWindow(window, show);
        UpdateWindow(window);
        std::vector<std::uint32_t> background(static_cast<std::size_t>(kWidth) * kHeight, 0xff202a3au);
        const magebros::vulkan::ImageView image{background.data(), kWidth, kHeight, kWidth};
        MSG message{};
        while (message.message != WM_QUIT) {
            if (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message); DispatchMessageA(&message); continue;
            }
            if (state.modelStep) {
                const auto n = static_cast<long long>(resources.ids.size());
                const auto offset = static_cast<long long>(state.modelStep) % n;
                current = static_cast<std::size_t>((static_cast<long long>(current) + offset + n) % n);
                state.modelStep = 0;
                select();
            }
            if (IsIconic(window)) { WaitMessage(); continue; }
            RECT client{};
            if (!GetClientRect(window, &client)) throw std::runtime_error("Cannot read window dimensions.");
            const auto width = static_cast<std::uint32_t>(client.right - client.left);
            const auto height = static_cast<std::uint32_t>(client.bottom - client.top);
            if (!width || !height) { WaitMessage(); continue; }
            if (!renderer.PresentModel(image, width, height, state.angle, error)) throw std::runtime_error(error);
        }
        renderer.Shutdown();
        return static_cast<int>(message.wParam);
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "Mage Bros Vulkan 3D model viewer", MB_OK | MB_ICONERROR);
        return 1;
    }
}
