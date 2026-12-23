#pragma once
#include <filesystem>
#include <string>
namespace magebros::vulkan {
bool ImportLinuxAssets(const std::filesystem::path& source,
                       const std::filesystem::path& destination,std::string& error);
}
