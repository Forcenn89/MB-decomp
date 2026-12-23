#pragma once

#include "compat/menu_compat.hpp"
#include <stdexcept>

namespace magebros::vulkan {
namespace registry_saves_detail {
inline void RequireSlotName(const std::string& name) {
    if(name.size()!=8||(name.compare(0,7,"1P_SLOT")!=0&&name.compare(0,7,"2P_SLOT")!=0)||name[7]<'0'||name[7]>'7')
        throw std::runtime_error("Invalid save slot name.");
}
inline void RegistryError(const char* operation,LSTATUS result) {
    throw std::runtime_error(std::string(operation)+" (Windows error "+std::to_string(result)+").");
}
} // namespace registry_saves_detail

inline MenuSaveStore::Backend OriginalSaveBackend() {
    using namespace registry_saves_detail;
    // Same 26-byte REG_BINARY records as the original 32-bit executable.
    constexpr const char* path="Software\\SaitoGames\\MageBros";
    MenuSaveStore::Backend backend;
    backend.read=[path](const std::string& name,void* data,std::size_t size){
        RequireSlotName(name);if(size!=sizeof(XSaveData))throw std::runtime_error("Invalid save size.");
        for(REGSAM view:{KEY_WOW64_32KEY,KEY_WOW64_64KEY}){
            HKEY key=nullptr;
            const auto opened=RegOpenKeyExA(HKEY_CURRENT_USER,path,0,KEY_QUERY_VALUE|view,&key);
            if(opened==ERROR_FILE_NOT_FOUND||opened==ERROR_INVALID_PARAMETER)continue;
            if(opened!=ERROR_SUCCESS)RegistryError("Open save key",opened);
            XSaveData saved{};DWORD type=0,bytes=sizeof(saved);
            const auto queried=RegQueryValueExA(key,name.c_str(),nullptr,&type,reinterpret_cast<BYTE*>(&saved),&bytes);
            RegCloseKey(key);
            if(queried==ERROR_FILE_NOT_FOUND||queried==ERROR_MORE_DATA)continue;
            if(queried!=ERROR_SUCCESS)RegistryError("Read save",queried);
            if(type==REG_BINARY&&bytes==sizeof(saved)&&saved.Valid()){
                std::memcpy(data,&saved,sizeof(saved));return true;
            }
        }
        return false;
    };
    backend.write=[path](const std::string& name,const void* data,std::size_t size){
        RequireSlotName(name);if(size!=sizeof(XSaveData))throw std::runtime_error("Invalid save size.");
        XSaveData saved{};std::memcpy(&saved,data,sizeof(saved));
        if(!saved.Valid())throw std::runtime_error("Invalid save data.");
        HKEY key=nullptr;
        const auto opened=RegCreateKeyExA(HKEY_CURRENT_USER,path,0,nullptr,REG_OPTION_NON_VOLATILE,
                                         KEY_SET_VALUE|KEY_WOW64_32KEY,nullptr,&key,nullptr);
        if(opened!=ERROR_SUCCESS)RegistryError("Create save key",opened);
        const auto written=RegSetValueExA(key,name.c_str(),0,REG_BINARY,reinterpret_cast<const BYTE*>(&saved),sizeof(saved));
        RegCloseKey(key);
        if(written!=ERROR_SUCCESS)RegistryError("Write save",written);
    };
    backend.erase=[path](const std::string& name){
        RequireSlotName(name);bool removed=false;
        for(REGSAM view:{KEY_WOW64_32KEY,KEY_WOW64_64KEY}){
            HKEY key=nullptr;
            const auto opened=RegOpenKeyExA(HKEY_CURRENT_USER,path,0,KEY_SET_VALUE|view,&key);
            if(opened==ERROR_FILE_NOT_FOUND||opened==ERROR_INVALID_PARAMETER)continue;
            if(opened!=ERROR_SUCCESS)RegistryError("Open save key for deletion",opened);
            const auto erased=RegDeleteValueA(key,name.c_str());RegCloseKey(key);
            if(erased==ERROR_FILE_NOT_FOUND)continue;
            if(erased!=ERROR_SUCCESS)RegistryError("Delete save",erased);
            removed=true;
        }
        return removed;
    };
    return backend;
}

} // namespace magebros::vulkan
