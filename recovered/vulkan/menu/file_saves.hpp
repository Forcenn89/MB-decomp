#pragma once

#include "compat/menu_compat.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>
#ifdef _WIN32
#include "registry_saves.hpp"
#endif

namespace magebros::vulkan {

namespace file_saves_detail {
inline bool ReadLength(std::istream& input,std::uint32_t& length) {
    unsigned char bytes[4]{};
    if(!input.read(reinterpret_cast<char*>(bytes),sizeof(bytes)))return false;
    length=static_cast<std::uint32_t>(bytes[0])|
           (static_cast<std::uint32_t>(bytes[1])<<8)|
           (static_cast<std::uint32_t>(bytes[2])<<16)|
           (static_cast<std::uint32_t>(bytes[3])<<24);
    return true;
}
inline void WriteLength(std::ostream& output,std::uint32_t length) {
    const unsigned char bytes[]{static_cast<unsigned char>(length),
        static_cast<unsigned char>(length>>8),static_cast<unsigned char>(length>>16),
        static_cast<unsigned char>(length>>24)};
    output.write(reinterpret_cast<const char*>(bytes),sizeof(bytes));
}
} // namespace file_saves_detail

inline MenuSaveStore::Backend FileSaveBackend(const std::filesystem::path& directory) {
    const auto slotPath = [directory](const std::string& name) {
        if (name.size() != 8 || (name.compare(0,7,"1P_SLOT") != 0 && name.compare(0,7,"2P_SLOT") != 0) ||
            name[7] < '0' || name[7] > '7') throw std::runtime_error("Invalid save slot name.");
        return directory / (name + ".sav");
    };
    const auto modelPath = [slotPath](const std::string& name) {
        auto file=slotPath(name);
        file.replace_extension(".models");
        return file;
    };
    MenuSaveStore::Backend backend;
    backend.read = [slotPath](const std::string& name, void* data, std::size_t size) {
        if (size != sizeof(XSaveData)) throw std::runtime_error("Invalid save size.");
        const auto file = slotPath(name);
        if (!std::filesystem::exists(file)) return false;
        std::ifstream input(file, std::ios::binary | std::ios::ate);
        if (!input) throw std::runtime_error("Cannot open save file.");
        if (input.tellg() != static_cast<std::streamoff>(sizeof(XSaveData))) return false;
        XSaveData saved{};
        input.seekg(0);
        if (!input.read(reinterpret_cast<char*>(&saved), sizeof(saved))) throw std::runtime_error("Cannot read save file.");
        if (!saved.Valid()) return false;
        std::memcpy(data, &saved, sizeof(saved));
        return true;
    };
    backend.write = [slotPath, directory](const std::string& name, const void* data, std::size_t size) {
        if (size != sizeof(XSaveData)) throw std::runtime_error("Invalid save size.");
        XSaveData saved{};
        std::memcpy(&saved, data, sizeof(saved));
        if (!saved.Valid()) throw std::runtime_error("Invalid save data.");
        const auto file = slotPath(name);
        std::filesystem::create_directories(directory);
        auto temporary = file;
        temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(&saved), sizeof(saved));
        output.close();
        if (!output) throw std::runtime_error("Cannot write save file. Use a writable launcher folder.");
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace save file.");
#else
        std::filesystem::rename(temporary, file);
#endif
    };
    backend.erase = [slotPath](const std::string& name) { return std::filesystem::remove(slotPath(name)); };
    backend.readModelChoices = [modelPath](const std::string& name,MenuModelChoices& choices) {
        const auto file=modelPath(name);
        if(!std::filesystem::exists(file))return false;
        std::ifstream input(file,std::ios::binary);
        if(!input)throw std::runtime_error("Cannot open player model selections.");
        constexpr char magic[]="MBMODEL1";
        char header[sizeof(magic)-1]{};
        if(!input.read(header,sizeof(header))||std::memcmp(header,magic,sizeof(header))!=0)return false;
        MenuModelChoices loaded{};
        for(auto* group:{&loaded.hands,&loaded.bodies})for(auto& value:*group){
            std::uint32_t length=0;
            if(!file_saves_detail::ReadLength(input,length)||length>4096)return false;
            value.resize(length);
            if(length&&!input.read(value.data(),static_cast<std::streamsize>(length)))return false;
            if(value.find('\0')!=std::string::npos)return false;
        }
        if(input.peek()!=std::char_traits<char>::eof())return false;
        choices=std::move(loaded);return true;
    };
    backend.writeModelChoices = [modelPath,directory](const std::string& name,const MenuModelChoices& choices) {
        const auto file=modelPath(name);
        std::filesystem::create_directories(directory);
        auto temporary=file;temporary+=".tmp";
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        if(!output)throw std::runtime_error("Cannot create player model selection file.");
        constexpr char magic[]="MBMODEL1";
        output.write(magic,sizeof(magic)-1);
        for(const auto* group:{&choices.hands,&choices.bodies})for(const auto& value:*group){
            if(value.size()>4096||value.find('\0')!=std::string::npos)
                throw std::runtime_error("Invalid player model name.");
            file_saves_detail::WriteLength(output,static_cast<std::uint32_t>(value.size()));
            output.write(value.data(),static_cast<std::streamsize>(value.size()));
        }
        output.close();
        if(!output)throw std::runtime_error("Cannot write player model selections.");
#ifdef _WIN32
        if(!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace player model selection file.");
#else
        std::filesystem::rename(temporary,file);
#endif
    };
    backend.eraseModelChoices = [modelPath](const std::string& name) {
        const auto file=modelPath(name);
        if(!std::filesystem::exists(file))return true;
        return std::filesystem::remove(file);
    };
    const auto audioPath=[slotPath](const std::string& name){
        auto file=slotPath(name);file.replace_extension(".audio");return file;
    };
    backend.readMusicVolume=[audioPath](const std::string& name,int& volume){
        const auto file=audioPath(name);
        if(!std::filesystem::exists(file))return false;
        std::ifstream input(file,std::ios::binary);
        if(!input)throw std::runtime_error("Cannot open audio settings.");
        char header[8]{};std::uint32_t loaded=100;
        if(!input.read(header,8)||std::memcmp(header,"MBAUDIO1",8)!=0||
           !file_saves_detail::ReadLength(input,loaded)||loaded>100||
           input.peek()!=std::char_traits<char>::eof())return false;
        volume=static_cast<int>(loaded);return true;
    };
    backend.writeMusicVolume=[audioPath,directory](const std::string& name,int volume){
        if(volume<0||volume>100)throw std::runtime_error("Invalid music volume.");
        const auto file=audioPath(name);auto temporary=file;temporary+=".tmp";
        std::filesystem::create_directories(directory);
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        output.write("MBAUDIO1",8);
        file_saves_detail::WriteLength(output,static_cast<std::uint32_t>(volume));
        output.close();if(!output)throw std::runtime_error("Cannot write audio settings.");
#ifdef _WIN32
        if(!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace audio settings.");
#else
        std::filesystem::rename(temporary,file);
#endif
    };
    backend.eraseMusicVolume=[audioPath](const std::string& name){
        const auto file=audioPath(name);
        return !std::filesystem::exists(file)||std::filesystem::remove(file);
    };
    return backend;
}
inline void PrepareLocalSaves(const std::filesystem::path& directory) {
    std::filesystem::create_directories(directory);
#ifdef _WIN32
    // One-time, read-only import. The marker prevents a deleted local slot from
    // reappearing from the old registry on the next run.
    const auto marker=directory/L"migration.version";
    if(std::filesystem::is_regular_file(marker))return;
    const auto previous=OriginalSaveBackend();
    const auto current=FileSaveBackend(directory);
    for(const char* mode:{"1P_SLOT","2P_SLOT"})for(int slot=0;slot<8;++slot){
        const auto name=std::string(mode)+std::to_string(slot);
        if(std::filesystem::exists(directory/(name+".sav")))continue;
        XSaveData saved{};
        if(previous.read(name,&saved,sizeof(saved)))current.write(name,&saved,sizeof(saved));
    }
    std::ofstream output(marker,std::ios::binary|std::ios::trunc);
    output<<"MAGEBROS_LOCAL_SAVES_1\n";
    output.close();
    if(!output)throw std::runtime_error("Cannot initialize the save folder beside the launcher.");
#endif
}

} // namespace magebros::vulkan
