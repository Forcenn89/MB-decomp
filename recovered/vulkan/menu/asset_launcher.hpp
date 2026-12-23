#pragma once

#include <filesystem>
#include <string>
#include <windows.h>

namespace magebros::vulkan {
std::filesystem::path ExecutableDirectory();
std::filesystem::path SelectOriginalFolder(HWND owner);
// These operations never launch or retain the original executable.
bool ImportGameAssets(const std::filesystem::path& source,
                      const std::filesystem::path& destination, std::string& error);
bool EnsureRuntimeFiles(const std::filesystem::path& directory, std::string& error);
} // namespace magebros::vulkan
