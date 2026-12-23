#include "../menu/file_saves.hpp"
#include "../menu/player_characters.hpp"
#include "../menu/player_wands.hpp"
#include "../level/custom_map.hpp"
#include <cassert>
#include <iostream>
using namespace magebros::vulkan;
// The portable menu regression harness provides these only for its fake
// WinMM queue. The native executable uses linux/music.cpp, not WinMM.
extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}
int main(int argc,char** argv){
    assert(argc==2);
    const std::filesystem::path root=argv[1];
    const auto backend=FileSaveBackend(root/"save");
    unsigned slots=0,audio=0,models=0,maps=0;
    for(const char* type:{"1P_SLOT","2P_SLOT"})for(unsigned i=0;i<8;++i){
        std::string name=std::string(type)+std::to_string(i);
        if(!std::filesystem::is_regular_file(root/"save"/(name+".sav")))continue;
        XSaveData data{};assert(backend.read(name,&data,sizeof(data)));++slots;
        if(std::filesystem::is_regular_file(root/"save"/(name+".audio"))){int volume;assert(backend.readMusicVolume(name,volume));++audio;}
        if(std::filesystem::is_regular_file(root/"save"/(name+".models"))){MenuModelChoices selections;assert(backend.readModelChoices(name,selections));++models;}
    }
    for(const auto& item:std::filesystem::directory_iterator(root/"Enhanced/maps")){
        if(!item.is_regular_file()||CustomMapWorld(item.path())<0||item.path().extension()!=".txt")continue;
        auto map=LoadCustomMap(item.path());assert(map.Rows()>0);++maps;
    }
    PlayerCharacters chars(root/"Enhanced/models/player");PlayerWands wands(root/"Enhanced/models/wands");
    assert(slots>0&&maps>0);
    std::cout<<"PASS: imported Windows data: "<<slots<<" saves, "<<models<<" model selections, "<<audio<<" volume settings, "<<maps<<" custom maps\n";
}
