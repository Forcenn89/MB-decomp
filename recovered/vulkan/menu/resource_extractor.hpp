#pragma once

#include <filesystem>
#include <string>

namespace magebros::vulkan {

bool ValidateAssetPack(const std::filesystem::path& directory, std::string& error);

void LauncherLogStage(const char* stage,bool clear=false) noexcept;

bool ExtractOriginalGame(const std::filesystem::path& sourceDirectory,
                         const std::filesystem::path& outputDirectory,
                         std::filesystem::path& sourceExecutable,
                         std::string& error);

} // namespace magebros::vulkan
