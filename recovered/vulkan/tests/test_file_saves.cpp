#include "../menu/file_saves.hpp"
#include <cassert>
#include <iostream>

using namespace magebros::vulkan;
namespace fs=std::filesystem;
extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}

int main(int argc,char** argv){
    assert(argc==3);
    const fs::path directory=argv[2];
    PrepareLocalSaves(directory);
    MenuSaveStore saves(FileSaveBackend(directory));
    const std::string phase=argv[1];
    if(phase=="write"){
        for(const char* mode:{"1P_SLOT","2P_SLOT"})for(int slot=0;slot<8;++slot){
            XSaveData data{};data.Reset();data.heroStatusA.gold=1500+slot;
            assert(saves.Set(std::string(mode)+std::to_string(slot),&data,sizeof(data)));
            assert(saves.SetMusicVolume(std::string(mode)+std::to_string(slot),slot*10));
        }
    }else if(phase=="reload-delete"){
        for(const char* mode:{"1P_SLOT","2P_SLOT"})for(int slot=0;slot<8;++slot){
            XSaveData data{};const auto name=std::string(mode)+std::to_string(slot);
            assert(saves.Get(name,&data,sizeof(data))&&data.heroStatusA.gold==1500+slot);
            assert(fs::file_size(directory/(name+".sav"))==sizeof(data));
            int volume=100;assert(saves.GetMusicVolume(name,volume)&&volume==slot*10);
        }
        assert(saves.Remove("1P_SLOT0"));
        XSaveData data{};data.Reset();data.heroStatusA.gold=6000;
        assert(saves.Set("2P_SLOT0",&data,sizeof(data))); // Atomic replacement of an existing slot.
    }else if(phase=="verify-deleted"){
        XSaveData data{};assert(!saves.Get("1P_SLOT0",&data,sizeof(data)));
        int volume=0;assert(!saves.GetMusicVolume("1P_SLOT0",volume)&&volume==100);
        assert(!fs::exists(directory/"1P_SLOT0.audio"));
        assert(saves.Get("2P_SLOT0",&data,sizeof(data))&&data.heroStatusA.gold==6000);
        assert(!saves.Set("../escape",&data,sizeof(data))&&!saves.TakeError().empty());
        data.heroStatusA.magicLevel=11;
        assert(!saves.Set("2P_SLOT0",&data,sizeof(data))&&!saves.TakeError().empty());
        assert(saves.Get("2P_SLOT0",&data,sizeof(data))&&data.heroStatusA.gold==6000);
        std::ofstream(directory/"1P_SLOT1.sav",std::ios::trunc)<<"bad";
        assert(!saves.Get("1P_SLOT1",&data,sizeof(data)));
        fs::remove(directory/"1P_SLOT2.sav");
        fs::create_directory(directory/"1P_SLOT2.sav");
        assert(!saves.Set("1P_SLOT2",&data,sizeof(data)));
        assert(!saves.TakeError().empty());
    }else assert(false);
    std::cout<<"PASS: local save process "<<phase<<"\n";
}
