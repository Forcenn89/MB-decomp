#pragma once

#include "../screen_layout.hpp"
#include "../input_mapping.hpp"
#ifdef _WIN32
#include <windows.h>
#endif
#include <filesystem>

namespace magebros::vulkan {

struct StartupSettings {
    PixelSize resolution = kMenuSize;
    bool disableIntro = true;
    bool displayFps = false;
    bool fullscreen = false;
    bool vsync = true;
    bool fxaa = false;
    bool smaa = false;
    bool ambientOcclusion = false;
    bool dynamicLights = false;
    bool dynamicShadows = false;
    bool hdTextures = true;
    KeyMapping keyMapping = DefaultKeyMapping();
};

#ifdef _WIN32
// Shows the original-style startup window (resolution, fullscreen, VSync,
// Display FPS, Disable intro, key mapping) and loads/saves the
// selection in the registry. Returns false when the user closes the window,
// so the game exits without starting.
bool ShowStartupLauncher(HINSTANCE instance, StartupSettings& settings, HMONITOR& monitor,
                         const std::filesystem::path& assetDirectory);

bool SaveRuntimeSettings(const StartupSettings& settings);

// Positions the game window for the chosen resolution/fullscreen mode.
RECT GameWindowRectangle(HMONITOR monitor, const StartupSettings& settings, DWORD style);

#else
bool ShowStartupLauncher(StartupSettings& settings, const std::filesystem::path& assetDirectory);
bool SaveRuntimeSettings(const StartupSettings& settings);
#endif

} // namespace magebros::vulkan
