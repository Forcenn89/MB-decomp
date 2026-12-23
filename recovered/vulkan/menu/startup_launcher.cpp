#include "startup_launcher.hpp"
#include "launcher_resource.h"

#include "asset_launcher.hpp"
#include "resource_extractor.hpp"
#include "music_converter.hpp"
#include "key_mapping_dialog.hpp"
#include "runtime_diagnostics.hpp"
#include <ole2.h>
#include <commctrl.h>
#include <shellapi.h>
#include <thread>
#include <filesystem>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace magebros::vulkan {
namespace {

constexpr wchar_t kSettingsKey[] = L"Software\\SaitoGames\\MageBros\\Vulkan";
constexpr wchar_t kSettingsValue[] = L"StartupSettings";
constexpr wchar_t kKeyMappingValue[] = L"KeyMapping";
constexpr DWORD kSettingsVersion = 1;
constexpr DWORD kKeyMappingVersion = 1;
enum SettingFlag : DWORD { SkipIntro = 1u, ShowFps = 2u, Fullscreen = 8u, VSync = 16u, FXAA = 32u, AmbientOcclusion = 64u, SMAA = 128u, DynamicLights = 256u, DynamicShadows = 512u, DisableHdTextures = 1024u };

constexpr std::size_t kKeyMappingDataSize = 4 + 2 * (1 + 8 * 3);

KeyMapping LoadKeyMapping() {
    auto mapping = DefaultKeyMapping();
    std::array<BYTE, kKeyMappingDataSize> data{};
    DWORD bytes = static_cast<DWORD>(data.size());
    if (RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, kKeyMappingValue, RRF_RT_REG_BINARY,
                     nullptr, data.data(), &bytes) != ERROR_SUCCESS || bytes != data.size())
        return mapping;
    DWORD version = 0;
    std::memcpy(&version, data.data(), sizeof(version));
    if (version != kKeyMappingVersion) return mapping;
    for (std::size_t player = 0; player < mapping.players.size(); ++player) {
        const std::size_t playerOffset = 4 + player * 25;
        const auto slot = data[playerOffset];
        if (slot >= 8) return DefaultKeyMapping();
        mapping.players[player].controllerSlot = slot;
        for (std::size_t action = 0; action < mapping.players[player].actions.size(); ++action) {
            const std::size_t offset = playerOffset + 1 + action * 3;
            const auto type = data[offset + 1];
            if (type > static_cast<BYTE>(GamepadBindingType::DirectInputAxis))
                return DefaultKeyMapping();
            auto& binding = mapping.players[player].actions[action];
            binding.keyboardScan = data[offset];
            binding.gamepadType = static_cast<GamepadBindingType>(type);
            binding.gamepadCode = data[offset + 2];
        }
    }
    return NormalizeKeyMapping(mapping);
}

bool SaveKeyMapping(const KeyMapping& sourceMapping) {
    const auto mapping=NormalizeKeyMapping(sourceMapping);
    std::array<BYTE, kKeyMappingDataSize> data{};
    const DWORD version = kKeyMappingVersion;
    std::memcpy(data.data(), &version, sizeof(version));
    for (std::size_t player = 0; player < mapping.players.size(); ++player) {
        const std::size_t playerOffset = 4 + player * 25;
        data[playerOffset] = mapping.players[player].controllerSlot;
        if (data[playerOffset] >= 8) return false;
        for (std::size_t action = 0; action < mapping.players[player].actions.size(); ++action) {
            const std::size_t offset = playerOffset + 1 + action * 3;
            const auto& binding = mapping.players[player].actions[action];
            data[offset] = binding.keyboardScan;
            data[offset + 1] = static_cast<BYTE>(binding.gamepadType);
            data[offset + 2] = binding.gamepadCode;
        }
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    const LSTATUS result = RegSetValueExW(key, kKeyMappingValue, 0, REG_BINARY,
        data.data(), static_cast<DWORD>(data.size()));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

bool ValidResolution(PixelSize size) {
    // Keep common monitor modes through 4K, while accepting additional modes
    // reported by the selected display. Larger modes are outside the launcher list.
    return size.width >= 640 && size.width <= 4096 && size.height >= 480 && size.height <= 4096;
}

StartupSettings LoadSettings() {
    StartupSettings settings;
    settings.keyMapping = LoadKeyMapping();
    std::array<DWORD, 4> data{};
    DWORD bytes = sizeof(data);
    if (RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, kSettingsValue, RRF_RT_REG_BINARY,
                     nullptr, data.data(), &bytes) != ERROR_SUCCESS ||
        bytes != sizeof(data) || data[0] != kSettingsVersion) return settings;

    const PixelSize size{static_cast<std::uint32_t>(data[1]), static_cast<std::uint32_t>(data[2])};
    if (ValidResolution(size)) settings.resolution = size;
    settings.disableIntro = (data[3] & SkipIntro) != 0;
    settings.displayFps = (data[3] & ShowFps) != 0;
    settings.fullscreen = (data[3] & Fullscreen) != 0;
    settings.vsync = (data[3] & VSync) != 0;
    settings.smaa = (data[3] & SMAA) != 0;
    settings.fxaa = !settings.smaa && (data[3] & FXAA) != 0;
    settings.ambientOcclusion = (data[3] & AmbientOcclusion) != 0;
    settings.dynamicLights = (data[3] & DynamicLights) != 0;
    settings.dynamicShadows = (data[3] & DynamicShadows) != 0;
    settings.hdTextures = (data[3] & DisableHdTextures) == 0;
    return settings;
}

bool SaveSettings(const StartupSettings& settings) {
    DWORD flags = 0;
    if (settings.disableIntro) flags |= SkipIntro;
    if (settings.displayFps) flags |= ShowFps;
    if (settings.fullscreen) flags |= Fullscreen;
    if (settings.vsync) flags |= VSync;
    if (settings.fxaa && !settings.smaa) flags |= FXAA;
    if (settings.smaa) flags |= SMAA;
    if (settings.ambientOcclusion) flags |= AmbientOcclusion;
    if (settings.dynamicLights) flags |= DynamicLights;
    if (settings.dynamicShadows) flags |= DynamicShadows;
    if (!settings.hdTextures) flags |= DisableHdTextures;
    const std::array<DWORD, 4> data{kSettingsVersion, settings.resolution.width,
                                   settings.resolution.height, flags};
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    const LSTATUS result = RegSetValueExW(key, kSettingsValue, 0, REG_BINARY,
                                         reinterpret_cast<const BYTE*>(data.data()), sizeof(data));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

MONITORINFOEXW GetMonitor(HMONITOR monitor) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO*>(&info)))
        throw std::runtime_error("Cannot read the display dimensions.");
    return info;
}

std::vector<PixelSize> ListResolutions(const MONITORINFOEXW& monitor, PixelSize saved) {
    static constexpr PixelSize kSizes[]{
        {640, 480}, {720, 480}, {800, 600}, {848, 480}, {854, 480}, {960, 540},
        {960, 600}, {960, 720}, {1024, 576}, {1024, 600}, {1024, 768}, {1152, 864},
        {1280, 720}, {1280, 800}, {1280, 960}, {1280, 1024}, {1360, 768}, {1366, 768},
        {1400, 1050}, {1440, 900}, {1440, 960}, {1600, 900}, {1600, 1200}, {1680, 1050},
        {1920, 1080}, {1920, 1200}, {2048, 1152}, {2048, 1536},
        {2560, 1080}, {2560, 1440}, {2560, 1600}, {2880, 1620}, {2880, 1800},
        {3200, 1800}, {3440, 1440}, {3840, 1600}, {3840, 2160}, {3840, 2400},
        {4096, 2160}, {4096, 2304}
    };
    std::vector<PixelSize> sizes(std::begin(kSizes), std::end(kSizes));
    sizes.push_back(saved);
    for (DWORD index = 0; ; ++index) {
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (!EnumDisplaySettingsW(monitor.szDevice, index, &mode)) break;
        const PixelSize size{static_cast<std::uint32_t>(mode.dmPelsWidth),
                             static_cast<std::uint32_t>(mode.dmPelsHeight)};
        if (ValidResolution(size)) sizes.push_back(size);
    }
    std::sort(sizes.begin(), sizes.end(), [](PixelSize a, PixelSize b) {
        return a.width == b.width ? a.height < b.height : a.width < b.width;
    });
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    return sizes;
}

constexpr UINT kImportComplete = WM_APP + 67;
constexpr UINT kMusicConvertComplete = WM_APP + 68;

std::wstring WideError(const std::string& error) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, error.data(), static_cast<int>(error.size()), nullptr, 0);
    std::wstring text(size > 0 ? size : 0, L'\0');
    if (size > 0) MultiByteToWideChar(CP_UTF8, 0, error.data(), static_cast<int>(error.size()), text.data(), size);
    return text.empty() ? L"The operation failed." : text;
}

struct DialogState {
    StartupSettings& settings;
    const std::vector<PixelSize>& sizes;
    const std::filesystem::path& assetDirectory;
    std::thread worker;
    bool ready = false, busy = false, imported = false, convertedMusic = false;
    std::string error;
    ~DialogState() { if (worker.joinable()) worker.join(); }
};

void LayoutDialog(HWND dialog) {
    const HDC screen = GetDC(dialog);
    const double scale = GetDeviceCaps(screen, LOGPIXELSY) / 96.0;
    ReleaseDC(dialog, screen);
    const auto px = [scale](int n) { return static_cast<int>(n * scale + 0.5); };
    const struct Place { int id, x, y, width, height; } places[]{
        {IDC_VULKAN_VERSION, 8, 8, 334, 14},
        {IDC_VULKAN_GROUP, 8, 28, 334, 216},
        {IDC_VULKAN_RESOLUTION_LABEL, 18, 52, 100, 16},
        {IDC_VULKAN_RESOLUTION, 122, 48, 212, 260},
        {IDC_VULKAN_DISABLE_INTRO, 18, 84, 152, 16},
        {IDC_VULKAN_FULLSCREEN, 190, 84, 140, 16},
        {IDC_VULKAN_DISPLAY_FPS, 18, 110, 152, 16},
        {IDC_VULKAN_VSYNC, 190, 110, 140, 16},
        {IDC_VULKAN_FXAA, 18, 132, 140, 100},
        {IDC_VULKAN_AO, 190, 136, 140, 16},
        {IDC_VULKAN_LIGHTS,18,158,156,16},
        {IDC_VULKAN_SHADOWS,190,158,140,16},
        {IDC_VULKAN_HD_TEXTURES,18,184,156,16},
        {IDC_VULKAN_KEY_MAPPING, 18, 206, 146, 24},
        {IDC_VULKAN_CONVERT_MUSIC, 174, 206, 160, 24},
        {IDC_VULKAN_STATUS, 10, 250, 330, 38},
        {IDOK, 8, 296, 74, 28},
        {IDC_VULKAN_SELECT_FOLDER, 88, 296, 174, 28},
        {IDCANCEL, 268, 296, 74, 28},
        {IDC_VULKAN_GENERALUSER_LICENSE, 8, 330, 334, 16},
        {IDC_VULKAN_DOWNLOAD_GAME, 8, 350, 334, 16}
    };
    for (const auto& p : places)
        SetWindowPos(GetDlgItem(dialog, p.id), nullptr, px(p.x), px(p.y), px(p.width), px(p.height),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    SendDlgItemMessageW(dialog, IDC_VULKAN_RESOLUTION, CB_SETMINVISIBLE, 14, 0);
    RECT frame{0, 0, px(350), px(370)};
    if (AdjustWindowRectEx(&frame, static_cast<DWORD>(GetWindowLongPtrW(dialog, GWL_STYLE)), FALSE,
                          static_cast<DWORD>(GetWindowLongPtrW(dialog, GWL_EXSTYLE)))) {
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const int width = frame.right - frame.left, height = frame.bottom - frame.top;
        SetWindowPos(dialog, nullptr, work.left + (work.right - work.left - width) / 2,
                     work.top + (work.bottom - work.top - height) / 2, width, height,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    const auto module=GetModuleHandleW(nullptr);
    const auto smallIcon=static_cast<HICON>(LoadImageW(module,MAKEINTRESOURCEW(IDI_MAGEBROS),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR|LR_SHARED));
    const auto largeIcon=static_cast<HICON>(LoadImageW(module,MAKEINTRESOURCEW(IDI_MAGEBROS),IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_DEFAULTCOLOR|LR_SHARED));
    SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
}

void RefreshPack(HWND dialog, DialogState& state) {
    std::string error;
    state.ready = ValidateAssetPack(state.assetDirectory, error);
    EnableWindow(GetDlgItem(dialog, IDOK), state.ready && !state.busy);
    EnableWindow(GetDlgItem(dialog, IDC_VULKAN_CONVERT_MUSIC), state.ready && !state.busy);
    EnableWindow(GetDlgItem(dialog, IDC_VULKAN_KEY_MAPPING), !state.busy);
    SetDlgItemTextW(dialog, IDC_VULKAN_STATUS, state.ready
        ? L"Game data ready. Click Start to play the Vulkan version."
        : L"Click Select original game folder to import the original game EXE and MIDI music.");
}

INT_PTR HandleLauncher(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    auto* state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        state = reinterpret_cast<DialogState*>(l);
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        LayoutDialog(dialog);
        const HWND resolutions = GetDlgItem(dialog, IDC_VULKAN_RESOLUTION);
        LRESULT selected = 0;
        for (std::size_t index = 0; index < state->sizes.size(); ++index) {
            const auto size = state->sizes[index];
            wchar_t label[32]{};
            std::swprintf(label, std::size(label), L"%u x %u", size.width, size.height);
            const auto item = SendMessageW(resolutions, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
            if (item < 0 || SendMessageW(resolutions, CB_SETITEMDATA, item, static_cast<LPARAM>(index)) == CB_ERR) {
                EndDialog(dialog, -2); return TRUE;
            }
            if (size == state->settings.resolution) selected = item;
        }
        SendMessageW(resolutions, CB_SETCURSEL, selected, 0);
        CheckDlgButton(dialog, IDC_VULKAN_DISABLE_INTRO, state->settings.disableIntro ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_DISPLAY_FPS, state->settings.displayFps ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_FULLSCREEN, state->settings.fullscreen ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_VSYNC, state->settings.vsync ? BST_CHECKED : BST_UNCHECKED);
        SendDlgItemMessageW(dialog,IDC_VULKAN_FXAA,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"FXAA"));
        SendDlgItemMessageW(dialog,IDC_VULKAN_FXAA,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"SMAA"));
        SendDlgItemMessageW(dialog,IDC_VULKAN_FXAA,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Off"));
        SendDlgItemMessageW(dialog,IDC_VULKAN_FXAA,CB_SETCURSEL,state->settings.smaa?1:state->settings.fxaa?0:2,0);
        CheckDlgButton(dialog, IDC_VULKAN_SHADOWS,state->settings.dynamicShadows?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_HD_TEXTURES,state->settings.hdTextures?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_LIGHTS, state->settings.dynamicLights ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_VULKAN_AO, state->settings.ambientOcclusion ? BST_CHECKED : BST_UNCHECKED);
        RefreshPack(dialog, *state);
        return TRUE;
    }
    if (!state) return FALSE;
    if (message == WM_CTLCOLORSTATIC &&
        (GetDlgCtrlID(reinterpret_cast<HWND>(l)) == IDC_VULKAN_GENERALUSER_LICENSE ||
         GetDlgCtrlID(reinterpret_cast<HWND>(l)) == IDC_VULKAN_DOWNLOAD_GAME)) {
        SetTextColor(reinterpret_cast<HDC>(w), RGB(0, 90, 210));
        SetBkMode(reinterpret_cast<HDC>(w), TRANSPARENT);
        return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_3DFACE));
    }
    if (message == WM_SETCURSOR && (reinterpret_cast<HWND>(w) ==
        GetDlgItem(dialog, IDC_VULKAN_GENERALUSER_LICENSE) || reinterpret_cast<HWND>(w) ==
        GetDlgItem(dialog, IDC_VULKAN_DOWNLOAD_GAME))) {
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32649)));
        return TRUE;
    }
    if (message == kImportComplete) {
        state->worker.join();
        state->busy = false;
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), TRUE);
        EnableWindow(GetDlgItem(dialog, IDCANCEL), TRUE);
        EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_ENABLED);
        RefreshPack(dialog, *state);
        if (state->imported) {
            SetDlgItemTextW(dialog, IDC_VULKAN_STATUS,
                L"Import complete. Original game files are no longer needed. Click Start.");
            runtime_diagnostics::Mark("import.complete");
        } else {
            runtime_diagnostics::Mark("import.failed");
            MessageBoxW(dialog, WideError(state->error).c_str(), L"Mage Bros. Vulkan", MB_OK | MB_ICONERROR);
        }
        return TRUE;
    }
    if (message == kMusicConvertComplete) {
        state->worker.join();
        state->busy = false;
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), TRUE);
        EnableWindow(GetDlgItem(dialog, IDCANCEL), TRUE);
        EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_ENABLED);
        RefreshPack(dialog, *state);
        if (state->convertedMusic) {
            SetDlgItemTextW(dialog, IDC_VULKAN_STATUS,
                L"Conversion complete. The game will use Enhanced\\music MP3 files automatically.");
        } else {
            MessageBoxW(dialog, WideError(state->error).c_str(), L"Mage Bros. Vulkan", MB_OK | MB_ICONERROR);
        }
        return TRUE;
    }
    if (message == WM_CLOSE) {
        if (!state->busy) EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
    case IDC_VULKAN_SELECT_FOLDER: {
        if (state->busy) return TRUE;
        const auto source = SelectOriginalFolder(dialog);
        if (source.empty()) return TRUE;
        state->busy = true;
        EnableWindow(GetDlgItem(dialog, IDOK), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_CONVERT_MUSIC), FALSE);
        EnableWindow(GetDlgItem(dialog, IDCANCEL), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_KEY_MAPPING), FALSE);
        EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
        SetDlgItemTextW(dialog, IDC_VULKAN_STATUS, L"Importing images, models, levels, sounds and MIDI music...");
        try {
            state->worker = std::thread([dialog, state, source] {
                try { state->imported = ImportGameAssets(source, state->assetDirectory, state->error); }
                catch (const std::exception& e) { state->imported = false; state->error = e.what(); }
                PostMessageW(dialog, kImportComplete, 0, 0);
            });
        } catch (...) {
            state->busy = false;
            EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), TRUE);
            EnableWindow(GetDlgItem(dialog, IDCANCEL), TRUE);
            EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_ENABLED);
            RefreshPack(dialog, *state);
            throw;
        }
        return TRUE;
    }
    case IDC_VULKAN_CONVERT_MUSIC: {
        if (state->busy || !state->ready) return TRUE;
        state->busy = true;
        state->convertedMusic = false;
        state->error.clear();
        EnableWindow(GetDlgItem(dialog, IDOK), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_CONVERT_MUSIC), FALSE);
        EnableWindow(GetDlgItem(dialog, IDCANCEL), FALSE);
        EnableWindow(GetDlgItem(dialog, IDC_VULKAN_KEY_MAPPING), FALSE);
        EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
        SetDlgItemTextW(dialog, IDC_VULKAN_STATUS,
            L"Converting MIDI tracks to MP3 with the built-in General MIDI sound bank...");
        try {
            state->worker = std::thread([dialog, state] {
                state->convertedMusic = ConvertGameMusic(state->assetDirectory, state->error);
                PostMessageW(dialog, kMusicConvertComplete, 0, 0);
            });
        } catch (...) {
            state->busy = false;
            EnableWindow(GetDlgItem(dialog, IDC_VULKAN_SELECT_FOLDER), TRUE);
            EnableWindow(GetDlgItem(dialog, IDCANCEL), TRUE);
            EnableMenuItem(GetSystemMenu(dialog, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_ENABLED);
            RefreshPack(dialog, *state);
            throw;
        }
        return TRUE;
    }
    case IDOK: {
        if (state->busy) return TRUE;
        if (!ValidateAssetPack(state->assetDirectory, state->error) ||
            !EnsureRuntimeFiles(state->assetDirectory, state->error)) {
            RefreshPack(dialog, *state);
            MessageBoxW(dialog, WideError(state->error).c_str(), L"Mage Bros. Vulkan", MB_OK | MB_ICONERROR);
            return TRUE;
        }
        const HWND resolutions = GetDlgItem(dialog, IDC_VULKAN_RESOLUTION);
        const auto item = SendMessageW(resolutions, CB_GETCURSEL, 0, 0);
        if (item == CB_ERR) return TRUE;
        const auto index = SendMessageW(resolutions, CB_GETITEMDATA, item, 0);
        if (index < 0 || static_cast<std::size_t>(index) >= state->sizes.size()) return TRUE;
        auto& settings = state->settings;
        settings.resolution = state->sizes[static_cast<std::size_t>(index)];
        settings.disableIntro = IsDlgButtonChecked(dialog, IDC_VULKAN_DISABLE_INTRO) == BST_CHECKED;
        settings.displayFps = IsDlgButtonChecked(dialog, IDC_VULKAN_DISPLAY_FPS) == BST_CHECKED;
        settings.fullscreen = IsDlgButtonChecked(dialog, IDC_VULKAN_FULLSCREEN) == BST_CHECKED;
        settings.vsync = IsDlgButtonChecked(dialog, IDC_VULKAN_VSYNC) == BST_CHECKED;
        const auto aa=SendDlgItemMessageW(dialog,IDC_VULKAN_FXAA,CB_GETCURSEL,0,0);
        settings.fxaa = aa==0;settings.smaa=aa==1;
        settings.dynamicShadows=IsDlgButtonChecked(dialog,IDC_VULKAN_SHADOWS)==BST_CHECKED;
        settings.hdTextures=IsDlgButtonChecked(dialog,IDC_VULKAN_HD_TEXTURES)==BST_CHECKED;
        settings.dynamicLights = IsDlgButtonChecked(dialog, IDC_VULKAN_LIGHTS) == BST_CHECKED;
        settings.ambientOcclusion = IsDlgButtonChecked(dialog, IDC_VULKAN_AO) == BST_CHECKED;
        if (!SaveSettings(settings))
            MessageBoxW(dialog, L"Settings could not be saved for the next launch.", L"Mage Bros.", MB_OK | MB_ICONWARNING);
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    case IDCANCEL:
        if (!state->busy) EndDialog(dialog, IDCANCEL);
        return TRUE;
    case IDC_VULKAN_KEY_MAPPING: {
        if (state->busy) return TRUE;
        auto edited = state->settings.keyMapping;
        if (ShowKeyMappingDialog(GetModuleHandleW(nullptr), dialog, edited,
                                 [](const KeyMapping& value) { return SaveKeyMapping(value); }))
            state->settings.keyMapping = edited;
        return TRUE;
    }
    case IDC_VULKAN_DOWNLOAD_GAME:
        if (HIWORD(w) == STN_CLICKED)
            ShellExecuteW(dialog, L"open", L"http://www.saitogames.com/magebros/",
                nullptr, nullptr, SW_SHOWNORMAL);
        return TRUE;
    case IDC_VULKAN_GENERALUSER_LICENSE:
        if (HIWORD(w) == STN_CLICKED)
            ShellExecuteW(dialog, L"open",
                L"https://github.com/planet-s/generaluser-gs/blob/master/LICENSE.txt",
                nullptr, nullptr, SW_SHOWNORMAL);
        return TRUE;
    default: return FALSE;
    }
}

INT_PTR CALLBACK LauncherProcedure(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    try { return HandleLauncher(dialog, message, w, l); }
    catch (const std::exception& e) {
        MessageBoxW(dialog, WideError(e.what()).c_str(), L"Mage Bros. Vulkan", MB_OK | MB_ICONERROR);
        if (message == WM_INITDIALOG) EndDialog(dialog, -2);
        return TRUE;
    }
}
} // namespace

bool SaveRuntimeSettings(const StartupSettings& settings){return SaveSettings(settings);}

bool ShowStartupLauncher(HINSTANCE instance, StartupSettings& settings, HMONITOR& monitor,
                         const std::filesystem::path& assetDirectory) {
    const HRESULT ole = OleInitialize(nullptr);
    if (FAILED(ole)) throw std::runtime_error("Cannot initialize the Windows folder picker.");
    struct OleScope { ~OleScope() { OleUninitialize(); } } oleScope;
    settings = LoadSettings();
    monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    const auto modes = ListResolutions(GetMonitor(monitor), settings.resolution);
    DialogState state{settings, modes, assetDirectory};
    const auto result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_VULKAN_LAUNCHER), nullptr,
                                       LauncherProcedure, reinterpret_cast<LPARAM>(&state));
    if (result < 0) throw std::runtime_error("Cannot open the Mage Bros. launcher.");
    return result == IDOK;
}

RECT GameWindowRectangle(HMONITOR monitor, const StartupSettings& settings, DWORD style) {
    const auto info = GetMonitor(monitor);
    if (settings.fullscreen) return info.rcMonitor;

    RECT frame{};
    if (!AdjustWindowRectEx(&frame, style, FALSE, 0))
        throw std::runtime_error("Cannot calculate the Mage Bros. window border.");
    const auto& work = info.rcWork;
    const LONG borderWidth = frame.right - frame.left, borderHeight = frame.bottom - frame.top;
    const PixelSize usable{static_cast<std::uint32_t>((std::max)(1L, work.right - work.left - borderWidth)),
                           static_cast<std::uint32_t>((std::max)(1L, work.bottom - work.top - borderHeight))};
    const auto client = FitRectangle(settings.resolution,
                                     {(std::min)(usable.width, settings.resolution.width),
                                      (std::min)(usable.height, settings.resolution.height)}).size;
    const LONG width = static_cast<LONG>(client.width) + borderWidth;
    const LONG height = static_cast<LONG>(client.height) + borderHeight;
    const LONG left = work.left + (work.right - work.left - width) / 2;
    const LONG top = work.top + (work.bottom - work.top - height) / 2;
    return {left, top, left + width, top + height};
}

} // namespace magebros::vulkan
