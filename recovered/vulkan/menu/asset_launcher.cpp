#include "asset_launcher.hpp"
#include "asset_paths.hpp"
#include "resource_extractor.hpp"
#include "runtime_diagnostics.hpp"

#include <shobjidl.h>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace magebros::vulkan {

void LauncherLogStage(const char* stage, bool) noexcept {
    runtime_diagnostics::Mark(stage ? stage : "launcher");
}

std::filesystem::path ExecutableDirectory() {
    std::vector<wchar_t> path(32768);
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!size || size >= path.size()) throw std::runtime_error("Cannot locate the launcher folder.");
    return std::filesystem::path(path.data()).parent_path();
}

std::filesystem::path SelectOriginalFolder(HWND owner) {
    IFileOpenDialog* picker = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&picker))))
        throw std::runtime_error("Cannot open the Windows folder picker.");
    DWORD options = 0;
    HRESULT result = picker->GetOptions(&options);
    if (SUCCEEDED(result)) result = picker->SetOptions(options | FOS_PICKFOLDERS |
        FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
    if (SUCCEEDED(result)) result = picker->SetTitle(
        L"Select original Mage Bros. folder (EXE and Music01.mid - Music06.mid)");
    if (SUCCEEDED(result)) result = picker->Show(owner);
    std::filesystem::path selected;
    if (SUCCEEDED(result)) {
        IShellItem* item = nullptr;
        result = picker->GetResult(&item);
        if (SUCCEEDED(result)) {
            PWSTR path = nullptr;
            result = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
            if (SUCCEEDED(result)) selected = path;
            CoTaskMemFree(path);
            item->Release();
        }
    }
    picker->Release();
    if (FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_CANCELLED))
        throw std::runtime_error("Windows could not read the selected folder.");
    return selected;
}

bool EnsureRuntimeFiles(const std::filesystem::path& directory, std::string& error) {
    try {
        // Only our shaders and our text artwork are embedded. Original images,
        // models, sounds, levels and MIDI always come from the selected folder.
        const struct Entry { WORD id; std::filesystem::path file; } entries[]{
            {799, AssetRawPath(directory, 799)},
            {800, AssetRawPath(directory, 800)},
            {801, directory / L"shaders" / L"level.vert.spv"},
            {802, directory / L"shaders" / L"level.frag.spv"},
            {803, directory / L"shaders" / L"fxaa.vert.spv"},
            {804, directory / L"shaders" / L"fxaa.frag.spv"},
            {805, directory / L"shaders" / L"smaa.frag.spv"}
        };
        const HMODULE module = GetModuleHandleW(nullptr);
        for (const auto& entry : entries) {
            const HRSRC found = FindResourceW(module, MAKEINTRESOURCEW(entry.id), MAKEINTRESOURCEW(10));
            const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
            const auto* bytes = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
            const DWORD size = found ? SizeofResource(module, found) : 0;
            if (!bytes || !size) throw std::runtime_error("A built-in Vulkan resource is missing. Rebuild the launcher.");
            std::ifstream input(entry.file, std::ios::binary | std::ios::ate);
            if (input && input.tellg() == static_cast<std::streamoff>(size)) {
                std::vector<char> previous(size);
                input.seekg(0);
                if (input.read(previous.data(), size) && std::equal(previous.begin(), previous.end(), bytes)) continue;
            }
            input.close();
            std::filesystem::create_directories(entry.file.parent_path());
            auto temporary = entry.file;
            temporary += L".tmp";
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output.write(bytes, size);
            output.close();
            if (!output || !MoveFileExW(temporary.c_str(), entry.file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                throw std::runtime_error("Cannot write Vulkan resources beside the launcher. Move it to a writable folder.");
            }
        }
        error.clear();
        return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}

bool ImportGameAssets(const std::filesystem::path& source,
                      const std::filesystem::path& destination, std::string& error) {
    const auto staging = destination.parent_path() /
        (L".MageBros-import-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    auto backup = staging;
    backup += L"-previous";
    bool previousMoved = false, ownStaging = false;
    try {
        if (!std::filesystem::create_directory(staging))
            throw std::runtime_error("Cannot create an import folder beside the launcher.");
        ownStaging = true;
        std::filesystem::path unusedExecutable;
        if (!ExtractOriginalGame(source, staging, unusedExecutable, error) ||
            !EnsureRuntimeFiles(staging, error) || !ValidateAssetPack(staging, error)) {
            std::error_code ignored;
            std::filesystem::remove_all(staging, ignored);
            return false;
        }
        if (std::filesystem::exists(destination)) {
            std::filesystem::rename(destination, backup);
            previousMoved = true;
        }
        std::filesystem::rename(staging, destination);
        std::error_code ignored;
        if (previousMoved) std::filesystem::remove_all(backup, ignored);
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = std::string("Import failed: ") + e.what();
        std::error_code rollback;
        if (previousMoved) {
            std::filesystem::rename(backup, destination, rollback);
            if (rollback) error += " Previous assets are preserved in: " + backup.u8string();
        }
        std::error_code ignored;
        if (ownStaging) std::filesystem::remove_all(staging, ignored);
        return false;
    }
}
} // namespace magebros::vulkan
