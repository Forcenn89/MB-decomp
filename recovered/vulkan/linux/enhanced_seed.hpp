#pragma once
#include <filesystem>
#include <system_error>

namespace magebros::vulkan {
// Install only missing files. Existing user files and symlinks are left alone.
inline bool EnsureEnhanced(const std::filesystem::path& seed,
                           const std::filesystem::path& target) {
    namespace fs=std::filesystem;
    std::error_code ec;
    const auto status=fs::symlink_status(target,ec);
    if(ec && ec!=std::errc::no_such_file_or_directory)return false;
    ec.clear();
    if(fs::is_symlink(status))return false;
    fs::create_directories(target,ec);
    if(ec)return false;
    for(const char* name:{"textures","models/player","models/wands","music","maps"}){
        fs::path current=target;
        for(const auto& part:fs::path(name)){
            current/=part;
            const auto st=fs::symlink_status(current,ec);
            if(ec && ec!=std::errc::no_such_file_or_directory)return false;
            ec.clear();
            if(fs::is_symlink(st))return false;
            fs::create_directory(current,ec);
            if(ec)return false;
        }
    }
    const bool present=fs::is_directory(seed,ec);
    if(ec || !present)return false;
    fs::recursive_directory_iterator it(seed,ec),end;
    if(ec)return false;
    for(;it!=end;it.increment(ec)){
        if(ec)return false;
        const auto src=it->path();
        const auto sourceStatus=it->symlink_status(ec);
        if(ec)return false;
        if(fs::is_symlink(sourceStatus)){it.disable_recursion_pending();continue;}
        const auto dest=target/src.lexically_relative(seed);
        const auto destStatus=fs::symlink_status(dest,ec);
        if(ec && ec!=std::errc::no_such_file_or_directory)return false;
        ec.clear();
        if(fs::is_symlink(destStatus)){it.disable_recursion_pending();continue;}
        if(fs::is_directory(sourceStatus)){
            fs::create_directories(dest,ec);
        }else if(fs::is_regular_file(sourceStatus)){
            if(!fs::exists(destStatus))fs::copy_file(src,dest,fs::copy_options::none,ec);
        }
        if(ec)return false;
    }
    return !ec;
}
}
