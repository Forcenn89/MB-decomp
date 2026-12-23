#pragma once

#include "level_data.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <chrono>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#endif

namespace magebros::vulkan {
// The original map does not contain a world/texture ID. Store it in the
// filename, keeping the map's bytes compatible with the original parser.
inline int CustomMapWorld(const std::filesystem::path& path) {
    const auto name=path.filename().u8string();
    if(name.size()<4 || (name[0]!='W'&&name[0]!='w') || name[1]<'1' || name[1]>'4' || name[2]!='_')return -1;
    return static_cast<int>(name[1]-'1');
}
inline std::string SerializeCustomMap(const LevelData& map) {
    if(map.world<0||map.world>3||map.Rows()<=0||map.Rows()>10000||map.cells.size()!=map.walls.size()*5)
        throw std::runtime_error("Invalid custom map.");
    std::string out;
    for(int z=map.Rows()-1;z>=0;--z){
        const char wall=map.walls[static_cast<std::size_t>(z)];
        if(wall=='\r'||wall=='\n'||wall=='|'||wall=='_'||wall=='\0')throw std::runtime_error("Invalid wall.");
        out+=wall;out+='|';
        for(int x=0;x<5;++x){char c=map.cells[static_cast<std::size_t>(z)*5+x].floor;
            if(c=='\r'||c=='\n'||c=='|'||!c)throw std::runtime_error("Invalid floor.");out+=c;}
        out+='|';
        for(int x=0;x<5;++x){char c=map.cells[static_cast<std::size_t>(z)*5+x].object;
            if(!c)c='-';if(c=='\r'||c=='\n'||c=='|')throw std::runtime_error("Invalid object.");out+=c;}
        out+="\r\n";
    }
    out+="______________________________\r\n";
    return out;
}
inline LevelData LoadCustomMap(const std::filesystem::path& path) {
    const int world=CustomMapWorld(path);if(world<0)throw std::runtime_error("Map name must start with W1_, W2_, W3_ or W4_.");
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    if(!input)throw std::runtime_error("Cannot open custom map.");
    const auto size=input.tellg();if(size<0||size>1024*1024)throw std::runtime_error("Custom map is too large.");
    input.seekg(0);std::string bytes{std::istreambuf_iterator<char>(input),{}};
    LevelData result;std::string error;
    if(!ParseLevel(bytes,world,0,result,error))throw std::runtime_error("Invalid custom map: "+error);
    return result;
}
inline void SaveCustomMap(const std::filesystem::path& path,const LevelData& map) {
    if(CustomMapWorld(path)!=map.world)throw std::runtime_error("Filename world does not match map texture set.");
    const auto bytes=SerializeCustomMap(map);
    auto temp=path;
    temp+=std::filesystem::path(L".tmp-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
    try{
        {std::ofstream out(temp,std::ios::binary|std::ios::trunc);
         if(!out||!out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()))||!out.flush())throw std::runtime_error("Cannot write custom map.");}
#ifdef _WIN32
        if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace custom map.");
#else
        std::filesystem::rename(temp,path);
#endif
    }catch(...){std::error_code ec;std::filesystem::remove(temp,ec);throw;}
}
}
