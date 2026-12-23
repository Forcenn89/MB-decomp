#pragma once

#include <filesystem>
#include <string>

namespace magebros::vulkan {

// Converts the six imported MIDI tracks to MP3 files in ../Enhanced/music.
// The source pack lives in <launcher directory>/Extracted.
bool ConvertGameMusic(const std::filesystem::path& assetDirectory, std::string& error);

} // namespace magebros::vulkan
