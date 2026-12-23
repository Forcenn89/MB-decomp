#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "resource_extractor.hpp"
#include "asset_paths.hpp"
#include "required_assets.hpp"
#include <set>
#include <sstream>

#include <algorithm>
#include <array>
#include <cwctype>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <exception>
#include <string_view>
#include <vector>

namespace magebros::vulkan {
namespace {

enum class ResourceKind { Bitmap, Raw, Wave };
struct ModuleHandle {
    HMODULE value=nullptr;
    ~ModuleHandle(){if(value)FreeLibrary(value);}
    ModuleHandle(const ModuleHandle&)=delete;
    ModuleHandle& operator=(const ModuleHandle&)=delete;
    explicit ModuleHandle(HMODULE module):value(module){}
};

std::uint16_t U16(const BYTE* p) {
    return static_cast<std::uint16_t>(p[0]|(static_cast<std::uint16_t>(p[1])<<8));
}
std::uint32_t U32(const BYTE* p) {
    return static_cast<std::uint32_t>(p[0])|
           (static_cast<std::uint32_t>(p[1])<<8)|
           (static_cast<std::uint32_t>(p[2])<<16)|
           (static_cast<std::uint32_t>(p[3])<<24);
}
void Put16(BYTE* p,std::uint16_t value) {
    p[0]=static_cast<BYTE>(value);p[1]=static_cast<BYTE>(value>>8);
}
void Put32(BYTE* p,std::uint32_t value) {
    p[0]=static_cast<BYTE>(value);p[1]=static_cast<BYTE>(value>>8);
    p[2]=static_cast<BYTE>(value>>16);p[3]=static_cast<BYTE>(value>>24);
}

bool DibPixelOffset(const BYTE* dib,std::size_t size,std::size_t& offset) {
    if(size<12)return false;
    const std::uint32_t header=U32(dib);
    std::uint64_t palette=0,extraMasks=0;
    if(header==12){
        if(size<12)return false;
        const std::uint16_t bits=U16(dib+10);
        if(bits<=8)palette=(std::uint64_t{1}<<bits)*3;
    }else{
        if(header<40||header>size)return false;
        const std::uint16_t bits=U16(dib+14);
        const std::uint32_t compression=U32(dib+16);
        std::uint32_t colors=U32(dib+32);
        if(!colors&&bits<=8)colors=1u<<bits;
        palette=static_cast<std::uint64_t>(colors)*4;
        if(header==40&&(compression==BI_BITFIELDS||compression==6))
            extraMasks=compression==6?16:12;
    }
    const std::uint64_t total=static_cast<std::uint64_t>(header)+palette+extraMasks;
    if(total>size)return false;
    offset=static_cast<std::size_t>(total);
    return true;
}

bool WriteBytes(const std::filesystem::path& path,const BYTE* bytes,std::size_t size) {
    std::ofstream output(path,std::ios::binary|std::ios::trunc);
    if(!output)return false;
    if(size)output.write(reinterpret_cast<const char*>(bytes),static_cast<std::streamsize>(size));
    output.close();
    return static_cast<bool>(output);
}

// DirectX .x files always start with the four-byte "xof " signature, in both
// the text and the compressed binary encodings. Resources with this header
// are additionally written as models/<id>.x next to the raw copies, so the
// original game models stay available in their native format.
bool LooksLikeXModel(const BYTE* bytes,std::size_t size) {
    return size>=4&&bytes[0]=='x'&&bytes[1]=='o'&&bytes[2]=='f'&&bytes[3]==' ';
}

bool WriteXModelFile(const std::filesystem::path& root,std::uint16_t id,
                     const BYTE* bytes,std::size_t size) {
    const auto directory=root/L"models";
    std::filesystem::create_directories(directory);
    wchar_t name[24]{};
    swprintf_s(name,L"%u.x",static_cast<unsigned>(id));
    return WriteBytes(directory/name,bytes,size);
}

bool WriteBitmapFile(const std::filesystem::path& path,const BYTE* dib,std::size_t size) {
    if(size>std::numeric_limits<std::uint32_t>::max()-14u)return false;
    std::size_t pixelOffset=0;
    if(!DibPixelOffset(dib,size,pixelOffset)||pixelOffset>std::numeric_limits<std::uint32_t>::max()-14u)return false;
    std::array<BYTE,14> header{};
    Put16(header.data(),0x4d42);
    Put32(header.data()+2,static_cast<std::uint32_t>(size+14));
    Put32(header.data()+10,static_cast<std::uint32_t>(pixelOffset+14));
    std::ofstream output(path,std::ios::binary|std::ios::trunc);
    if(!output)return false;
    output.write(reinterpret_cast<const char*>(header.data()),static_cast<std::streamsize>(header.size()));
    output.write(reinterpret_cast<const char*>(dib),static_cast<std::streamsize>(size));
    output.close();
    return static_cast<bool>(output);
}

std::filesystem::path ResourcePath(const std::filesystem::path& root,ResourceKind kind,
                                   std::uint16_t id) {
    switch(kind){
    case ResourceKind::Bitmap:return AssetBitmapPath(root,id);
    case ResourceKind::Raw:return AssetRawPath(root,id);
    case ResourceKind::Wave:return AssetWavePath(root,id);
    }
    return {};
}

bool ExtractType(HMODULE module,LPCWSTR type,ResourceKind kind,
                 const std::filesystem::path& root,std::size_t& count,std::size_t& models,
                 std::string& error) {
    try{
        // Mage Bros. stores these resource names as numeric IDs. FindResourceExW
        // avoids calling back into this code from inside Win32 enumeration.
        for(std::uint32_t id=1;id<=0xffffu;++id){
            if((id&0x0fffu)==0){
                char stage[64]{};
                std::snprintf(stage,sizeof(stage),"extract.resource_scan.%u",id);
                LauncherLogStage(stage);
            }
            const auto name=MAKEINTRESOURCEW(id);
            HRSRC info=FindResourceExW(module,type,name,0x0409);
            if(!info)info=FindResourceW(module,name,type);
            if(!info)continue;

            char stage[64]{};
            std::snprintf(stage,sizeof(stage),"extract.resource_id.%u.begin",id);
            LauncherLogStage(stage);
            const DWORD size=SizeofResource(module,info);
            const HGLOBAL loaded=LoadResource(module,info);
            const auto* bytes=loaded?static_cast<const BYTE*>(LockResource(loaded)):nullptr;
            if(!bytes||!size){error="An original game resource is empty.";return false;}

            const auto path=ResourcePath(root,kind,static_cast<std::uint16_t>(id));
            std::filesystem::create_directories(path.parent_path());
            const bool written=kind==ResourceKind::Bitmap
                ?WriteBitmapFile(path,bytes,size)
                :WriteBytes(path,bytes,size);
            if(!written){error="Cannot write extracted game resources.";return false;}
            if(kind==ResourceKind::Raw&&LooksLikeXModel(bytes,size)){
                if(!WriteXModelFile(root,static_cast<std::uint16_t>(id),bytes,size)){
                    error="Cannot write the extracted DirectX models.";return false;
                }
                ++models;
            }
            ++count;
            std::snprintf(stage,sizeof(stage),"extract.resource_id.%u.complete",id);
            LauncherLogStage(stage);
        }
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
     catch(...){error="Unexpected error while extracting a game resource.";return false;}
}

HMODULE OpenResourceModule(const std::filesystem::path& executable) {
    return LoadLibraryExW(executable.c_str(),nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
}

bool IsMageBrosExecutable(const std::filesystem::path& executable) {
    ModuleHandle module(OpenResourceModule(executable));
    if(!module.value)return false;
    const bool matches=FindResourceW(module.value,MAKEINTRESOURCEW(0x11c),MAKEINTRESOURCEW(10))!=nullptr&&
                       FindResourceW(module.value,MAKEINTRESOURCEW(246),MAKEINTRESOURCEW(2))!=nullptr;
    return matches;
}

bool FindExecutable(const std::filesystem::path& directory,std::filesystem::path& result) {
    LauncherLogStage("extract.scan_executables");
    std::error_code ec;
    for(std::filesystem::directory_iterator it(directory,ec),end;!ec&&it!=end;it.increment(ec)){
        if(!it->is_regular_file(ec)||ec)continue;
        std::wstring extension=it->path().extension().wstring();
        std::transform(extension.begin(),extension.end(),extension.begin(),[](wchar_t c){return static_cast<wchar_t>(std::towlower(c));});
        if(extension==L".exe"&&IsMageBrosExecutable(it->path())){result=it->path();return true;}
    }
    return false;
}

bool CopyMidiFiles(const std::filesystem::path& source,const std::filesystem::path& root) {
    const auto destination=root/L"midi";
    std::filesystem::create_directories(destination);
    for(int index=1;index<=6;++index){
        wchar_t name[16]{};
        swprintf_s(name,L"Music%02d.mid",index);
        auto from=source/name;
        if(!std::filesystem::is_regular_file(from)) from += L"i"; // .midi is accepted too.
        std::ifstream input(from,std::ios::binary);
        char header[14]{};
        if(!input.read(header,sizeof(header))||std::string_view(header,4)!="MThd"||
           header[4]!=0||header[5]!=0||header[6]!=0||static_cast<unsigned char>(header[7])!=6)return false;
        input.close();
        std::filesystem::copy_file(from,destination/name,std::filesystem::copy_options::overwrite_existing);
    }
    return true;
}

bool RequiredFilesExist(const std::filesystem::path& root,std::string& error) {
    const auto check=[&](const auto& ids,auto path){
        for(auto id:ids){
            const auto file=path(root,id);
            if(!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)==0){
                error="Missing required resource: "+file.filename().u8string();return false;
            }
        }
        return true;
    };
    return check(kRequiredBitmaps,AssetBitmapPath)&&check(kRequiredRaw,AssetRawPath)&&
           check(kRequiredWaves,AssetWavePath);
}

bool WriteManifest(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> files;
    for(const auto& entry:std::filesystem::recursive_directory_iterator(root))
        if(entry.is_regular_file())files.push_back(entry.path());
    std::sort(files.begin(),files.end());
    std::ofstream output(root/L"asset-pack.version",std::ios::binary|std::ios::trunc);
    output<<"MAGEBROS_ASSET_PACK_2\n";
    for(const auto& file:files)
        output<<file.lexically_relative(root).generic_u8string()<<' '<<std::filesystem::file_size(file)<<'\n';
    output.close();
    return static_cast<bool>(output);
}

} // namespace

bool ExtractOriginalGame(const std::filesystem::path& sourceDirectory,
                         const std::filesystem::path& outputDirectory,
                         std::filesystem::path& sourceExecutable,
                         std::string& error) {
    try{
        LauncherLogStage("extract.begin");
        sourceExecutable.clear();
        if(!std::filesystem::is_directory(sourceDirectory)){
            LauncherLogStage("extract.source_directory.invalid");
            error="Select a folder containing the original Mage Bros. game.";return false;
        }
        if(!FindExecutable(sourceDirectory,sourceExecutable)){
            LauncherLogStage("extract.executable.not_found");
            error="No Mage Bros. executable with the required level and bitmap resources was found.";return false;
        }
        LauncherLogStage("extract.executable_found");
        for(int index=1;index<=6;++index){
            wchar_t name[16]{};swprintf_s(name,L"Music%02d.mid",index);
            if(!std::filesystem::is_regular_file(sourceDirectory/name)&&
               !std::filesystem::is_regular_file(sourceDirectory/(std::wstring(name)+L"i"))){
                LauncherLogStage("extract.midi_file.missing");
                error="The selected folder must contain Music01.mid through Music06.mid (.midi is also accepted).";return false;
            }
        }

        // Caller owns a fresh staging directory; never clear an existing pack.
        std::error_code ec;
        std::filesystem::create_directories(outputDirectory);

        LauncherLogStage("extract.open_resource_module");
        ModuleHandle module(OpenResourceModule(sourceExecutable));
        if(!module.value){LauncherLogStage("extract.open_resource_module.failed");error="Cannot read resources from the selected Mage Bros. executable.";return false;}
        std::size_t bitmaps=0,rawResources=0,waves=0,models=0;
        LauncherLogStage("extract.bitmap_resources.begin");
        bool ok=ExtractType(module.value,MAKEINTRESOURCEW(2),ResourceKind::Bitmap,outputDirectory,bitmaps,models,error);
        if(ok){
            LauncherLogStage("extract.bitmap_resources.complete");
            LauncherLogStage("extract.rcdata_resources.begin");
            ok=ExtractType(module.value,MAKEINTRESOURCEW(10),ResourceKind::Raw,outputDirectory,rawResources,models,error);
        }
        if(ok){
            LauncherLogStage("extract.rcdata_resources.complete");
            char stage[64]{};
            std::snprintf(stage,sizeof(stage),"extract.model_files.complete.%u",static_cast<unsigned>(models));
            LauncherLogStage(stage);
            LauncherLogStage("extract.wave_resources.begin");
            ok=ExtractType(module.value,L"WAVE",ResourceKind::Wave,outputDirectory,waves,models,error);
        }
        if(ok)LauncherLogStage("extract.wave_resources.complete");
        if(!ok){LauncherLogStage("extract.resource_enumeration.failed");std::filesystem::remove_all(outputDirectory,ec);return false;}
        LauncherLogStage("extract.resource_enumeration.complete");
        if(!RequiredFilesExist(outputDirectory,error)){
            LauncherLogStage("extract.required_resources.missing");
            return false;
        }
        if(!CopyMidiFiles(sourceDirectory,outputDirectory)){
            LauncherLogStage("extract.midi_copy.failed");
            std::filesystem::remove_all(outputDirectory,ec);
            error="The MIDI music files could not be copied from the selected folder.";return false;
        }
        LauncherLogStage("extract.midi_copy.complete");
        if(!WriteManifest(outputDirectory)){
            error="Cannot finalize extracted game data.";return false;
        }
        error.clear();
        LauncherLogStage("extract.complete");
        return true;
    }catch(const std::exception& e){error=e.what();LauncherLogStage(e.what());return false;}
     catch(...){LauncherLogStage("extract.unexpected_exception");error="Unexpected error while extracting the original game data.";return false;}
}

bool ValidateAssetPack(const std::filesystem::path& directory,std::string& error) {
    try {
        if(!RequiredFilesExist(directory,error))return false;
        std::ifstream manifest(directory/L"asset-pack.version",std::ios::binary);
        std::string version;
        std::getline(manifest,version);
        if(version!="MAGEBROS_ASSET_PACK_2"){
            error="Select the original folder to import game data for this launcher.";return false;
        }
        std::set<std::string> listed;
        std::string relative;
        std::uintmax_t bytes=0;
        while(manifest>>relative>>bytes){
            const std::filesystem::path name=std::filesystem::u8path(relative);
            if(name.is_absolute()||name.has_root_path()||relative.find("..")!=std::string::npos||
               relative.find('\\')!=std::string::npos||relative.find(':')!=std::string::npos||
               !listed.insert(relative).second||bytes==0||
               !std::filesystem::is_regular_file(directory/name)||
               std::filesystem::file_size(directory/name)!=bytes){
                error="Game data is incomplete. Select the original folder to import it again.";return false;
            }
        }
        if(!manifest.eof()) {error="Invalid game data inventory.";return false;}
        const auto checkListed=[&](const auto& ids,auto path){
            for(auto id:ids)
                if(!listed.count(path(directory,id).lexically_relative(directory).generic_u8string()))return false;
            return true;
        };
        if(!checkListed(kRequiredBitmaps,AssetBitmapPath)||!checkListed(kRequiredRaw,AssetRawPath)||
           !checkListed(kRequiredWaves,AssetWavePath)){
            error="Game data inventory is incomplete.";return false;
        }
        for(int index=1;index<=6;++index){
            wchar_t name[16]{};swprintf_s(name,L"Music%02d.mid",index);
            if(!listed.count((std::filesystem::path("midi")/name).generic_u8string())){
                error="MIDI music is missing. Import the original folder again.";return false;
            }
        }
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

} // namespace magebros::vulkan
