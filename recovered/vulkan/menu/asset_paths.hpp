#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace magebros::vulkan {

inline std::filesystem::path AssetBitmapPath(const std::filesystem::path& root,std::uint16_t id) {
    return root/L"resources"/L"bitmap"/(std::to_wstring(id)+L".bmp");
}

inline std::filesystem::path EnhancedTexturePath(const std::filesystem::path& extractedRoot,
                                                  std::uint16_t id) {
    return extractedRoot.parent_path()/L"Enhanced"/L"textures"/
           (std::to_wstring(id)+L".bmp");
}

inline std::filesystem::path EnhancedModelsPath(const std::filesystem::path& extractedRoot) {
    return extractedRoot.parent_path()/L"Enhanced"/L"models";
}

inline std::filesystem::path TextureBitmapPath(const std::filesystem::path& extractedRoot,
                                                std::uint16_t id,bool hdTextures) {
    if(hdTextures){
        const auto enhanced=EnhancedTexturePath(extractedRoot,id);
        std::error_code error;
        if(std::filesystem::is_regular_file(enhanced,error)&&!error)return enhanced;
    }
    return AssetBitmapPath(extractedRoot,id);
}

inline std::filesystem::path AssetRawPath(const std::filesystem::path& root,std::uint16_t id) {
    return root/L"resources"/L"rcdata"/(std::to_wstring(id)+L".bin");
}

inline std::filesystem::path AssetWavePath(const std::filesystem::path& root,std::uint16_t id) {
    return root/L"resources"/L"wave"/(std::to_wstring(id)+L".wav");
}

inline std::filesystem::path AssetMidiPath(const std::filesystem::path& root,const char* name) {
    return root/L"midi"/std::filesystem::path(name);
}

inline std::filesystem::path AssetMidiPath(const std::filesystem::path& root,const wchar_t* name) {
    return root/L"midi"/std::filesystem::path(name);
}

} // namespace magebros::vulkan
