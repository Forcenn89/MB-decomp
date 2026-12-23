#include "../menu/compat/menu_compat.hpp"
#include "bitmap_assets.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
// Exercise the production registry adapter through a file-backed imitation of
// the six Win32 calls. Each test phase runs as a new OS process.
using REGSAM=DWORD;
using LSTATUS=long;
constexpr REGSAM KEY_QUERY_VALUE=1,KEY_SET_VALUE=2,KEY_WOW64_32KEY=0x200,KEY_WOW64_64KEY=0x100;
constexpr DWORD REG_OPTION_NON_VOLATILE=0,REG_BINARY=3;
constexpr LSTATUS ERROR_SUCCESS=0,ERROR_FILE_NOT_FOUND=2,ERROR_ACCESS_DENIED=5,ERROR_INVALID_PARAMETER=87,ERROR_MORE_DATA=234;
namespace registry_test {
fs::path directory;
bool denyWrites=false,denyDeletes=false;
struct Key{fs::path path;};
fs::path View(REGSAM access){return (access&KEY_WOW64_64KEY)?directory/"64":directory;}
void CheckPath(const char* path){assert(std::string(path)=="Software\\SaitoGames\\MageBros");}
}
LSTATUS RegOpenKeyExA(HKEY,const char* path,DWORD,REGSAM access,HKEY* out){
    registry_test::CheckPath(path);const auto view=registry_test::View(access);
    if(!fs::is_directory(view))return ERROR_FILE_NOT_FOUND;
    *out=new registry_test::Key{view};return ERROR_SUCCESS;
}
LSTATUS RegCreateKeyExA(HKEY,const char* path,DWORD,char*,DWORD,REGSAM access,void*,HKEY* out,DWORD*){
    registry_test::CheckPath(path);assert((access&KEY_WOW64_32KEY)!=0);
    if(registry_test::denyWrites)return ERROR_ACCESS_DENIED;
    const auto view=registry_test::View(access);fs::create_directories(view);*out=new registry_test::Key{view};return ERROR_SUCCESS;
}
LSTATUS RegCloseKey(HKEY key){delete static_cast<registry_test::Key*>(key);return ERROR_SUCCESS;}
LSTATUS RegQueryValueExA(HKEY key,const char* name,DWORD*,DWORD* type,BYTE* out,DWORD* size){
    const auto file=static_cast<registry_test::Key*>(key)->path/name;
    if(!fs::exists(file))return ERROR_FILE_NOT_FOUND;
    *type=REG_BINARY;const auto bytes=static_cast<DWORD>(fs::file_size(file));
    if(bytes>*size){*size=bytes;return ERROR_MORE_DATA;}
    std::ifstream input(file,std::ios::binary);input.read(reinterpret_cast<char*>(out),bytes);*size=bytes;
    return input?ERROR_SUCCESS:ERROR_ACCESS_DENIED;
}
LSTATUS RegSetValueExA(HKEY key,const char* name,DWORD,DWORD type,const BYTE* data,DWORD size){
    assert(type==REG_BINARY&&size==26);
    if(registry_test::denyWrites)return ERROR_ACCESS_DENIED;
    std::ofstream output(static_cast<registry_test::Key*>(key)->path/name,std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(data),size);return output?ERROR_SUCCESS:ERROR_ACCESS_DENIED;
}
LSTATUS RegDeleteValueA(HKEY key,const char* name){
    if(registry_test::denyDeletes)return ERROR_ACCESS_DENIED;
    return fs::remove(static_cast<registry_test::Key*>(key)->path/name)?ERROR_SUCCESS:ERROR_FILE_NOT_FOUND;
}
#include "../menu/registry_saves.hpp"
namespace {
MenuSaveStore::Backend FileBackend(const fs::path& directory) {
    registry_test::directory=directory;
    return magebros::vulkan::OriginalSaveBackend();
}
void Key(XApplication& app,int scan){app.GetDInput()->SetKey(scan,true);app.FrameMove(1);app.GetDInput()->SetKey(scan,false);}
void Advance(XApplication& app){for(int i=0;i<30;++i)app.FrameMove(10);}
void Validate(const XSaveData& data,int slot,bool single){
    assert(data.Valid()&&data.heroStatusA.gold==1200+slot&&data.heroStatusA.magicLevel==3&&data.heroStatusA.wandType==4);
    assert(data.heroStatusB.gold==201+slot&&data.heroStatusB.magicLevel==6&&data.heroStatusB.wandType==5);
    assert(data.levelStatus.currentLevel==(single?slot:7-slot));
}
void WriteSaves(const fs::path& path){
    MenuSaveStore saves(FileBackend(path));
    XApplication app([](WORD id){return LoadBitmapAsset<MenuBitmap>(id);},nullptr,nullptr,saves);
    for(bool single:{true,false})for(int slot=0;slot<8;++slot){
        XSaveData data{};data.Reset();data.heroStatusA.gold=1200+slot;data.heroStatusA.magicLevel=3;data.heroStatusA.wandType=4;
        data.heroStatusB.gold=201+slot;data.heroStatusB.magicLevel=6;data.heroStatusB.wandType=5;
        data.levelStatus.currentLevel=single?slot:7-slot;data.levelStatus.maxSelLevel[0]=7;
        app.singlePlayer=single;app.saveSlotNo=slot;app.SetSaveData(data);app.DoSaveData();
        assert(saves.TakeError().empty());
        const auto key=std::string(single?"1P_SLOT":"2P_SLOT")+std::to_string(slot);
        assert(fs::file_size(path/key)==26);
    }
}
void ReadAndDeleteSaves(const fs::path& path){
    MenuSaveStore saves(FileBackend(path));
    for(bool single:{true,false})for(int slot=0;slot<8;++slot){
        XSaveData data{};const auto key=std::string(single?"1P_SLOT":"2P_SLOT")+std::to_string(slot);
        assert(saves.Get(key,&data,sizeof(data)));Validate(data,slot,single);
    }
    XApplication app([](WORD id){return LoadBitmapAsset<MenuBitmap>(id);},nullptr,nullptr,saves);
    fs::create_directories(path/"64");
    fs::copy_file(path/"1P_SLOT0",path/"64/1P_SLOT0");
    app.SetState(XApplication::START_SELSLOT);app.FrameMove(1);Advance(app);
    // Original dialog starts on CANCEL. Enter preserves the slot.
    Key(app,0xd3);Key(app,0x1c);assert(fs::exists(path/"1P_SLOT0"));
    Key(app,0xd3);Key(app,0xcb);Key(app,0x1c);assert(!fs::exists(path/"1P_SLOT0"));
    assert(!fs::exists(path/"64/1P_SLOT0"));
    assert(fs::exists(path/"2P_SLOT0"));
}
void VerifyDeletion(const fs::path& path){
    MenuSaveStore saves(FileBackend(path));XSaveData data{};
    assert(!saves.Get("1P_SLOT0",&data,sizeof(data)));
    assert(saves.Get("2P_SLOT0",&data,sizeof(data)));Validate(data,0,false);
    assert(saves.Get("1P_SLOT7",&data,sizeof(data)));Validate(data,7,true);
    // Read backend contents on each access; no stale cached save reappears.
    fs::remove(path/"1P_SLOT7");assert(!saves.Get("1P_SLOT7",&data,sizeof(data)));
    MenuSaveStore denied(FileBackend(path));registry_test::denyWrites=true;registry_test::denyDeletes=true;
    data.heroStatusA.magicLevel=7;assert(!denied.Set("2P_SLOT0",&data,sizeof(data)));
    assert(denied.TakeError().find("Windows error 5")!=std::string::npos&&denied.TakeError().empty());
    assert(!denied.Remove("2P_SLOT0"));assert(denied.TakeError().find("Windows error 5")!=std::string::npos);
    registry_test::denyWrites=false;registry_test::denyDeletes=false;
    assert(saves.Get("2P_SLOT0",&data,sizeof(data)));Validate(data,0,false);
    assert(!saves.Set("invalid",&data,sizeof(data))&&!saves.TakeError().empty());
    data.heroStatusA.magicLevel=11;assert(!saves.Set("2P_SLOT0",&data,sizeof(data))&&!saves.TakeError().empty());
    assert(saves.Get("2P_SLOT0",&data,sizeof(data)));Validate(data,0,false);
    // Read a native-view-only original slot, and delete it without resurrection.
    fs::copy_file(path/"2P_SLOT7",path/"64/2P_SLOT7");fs::remove(path/"2P_SLOT7");
    assert(saves.Get("2P_SLOT7",&data,sizeof(data)));Validate(data,7,false);
    assert(saves.Remove("2P_SLOT7")&&!saves.Get("2P_SLOT7",&data,sizeof(data)));
    std::ofstream(path/"1P_SLOT7",std::ios::binary)<<"bad";
    assert(!saves.Get("1P_SLOT7",&data,sizeof(data))&&saves.TakeError().empty());
}
}
extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}
int main(int argc,char** argv){
    assert(argc==3);const fs::path path=argv[2];fs::create_directories(path);
    if(std::string(argv[1])=="write")WriteSaves(path);
    else if(std::string(argv[1])=="reload-delete")ReadAndDeleteSaves(path);
    else if(std::string(argv[1])=="verify-deleted")VerifyDeletion(path);
    else throw std::runtime_error("Unknown test phase");
    std::cout<<"PASS: persistent save process "<<argv[1]<<"\n";
}
