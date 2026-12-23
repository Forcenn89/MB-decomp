#include "../menu/compat/menu_compat.hpp"
#include "../gameplay/legacy_compat.hpp"
#include "../gameplay/progress_transfer.hpp"
#include "../menu/level_music.hpp"
#include "bitmap_assets.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace legacy=magebros::vulkan::legacy;
namespace magebros::vulkan::legacy {
struct ObjectProbe { static void Camera(Runtime& r,float z){r.camera_.SetZ(z);} };
}
namespace {
std::mutex midiMutex;
std::condition_variable midiChanged;
std::vector<std::string> midiCommands;
bool holdMidiOpen=false;
bool failMp3Open=false;
std::size_t CountCommand(const char* command) {
    return static_cast<std::size_t>(std::count(midiCommands.begin(),midiCommands.end(),command));
}
void MidiBarrier(JMidiList& midi) {
    std::unique_lock<std::mutex> lock(midiMutex);
    const auto before=CountCommand("play MUSIC notify");
    midi.Pause();midi.Resume();
    assert(midiChanged.wait_for(lock,std::chrono::seconds(3),[&]{return CountCommand("play MUSIC notify")>before;}));
}
std::vector<std::string> OpenedTracks() {
    std::lock_guard<std::mutex> lock(midiMutex);std::vector<std::string> result;
    for(const auto& command:midiCommands)if(command.rfind("open ",0)==0)result.push_back(command);
    return result;
}
MenuBitmap Bitmap(WORD id) {return LoadBitmapAsset<MenuBitmap>(id);}
void AdvanceMenu(XApplication& app,int count=30) {while(count--)app.FrameMove(10);}
void MenuKey(XApplication& app,int scan) {
    app.GetDInput()->SetKey(scan,true);app.FrameMove(1);app.GetDInput()->SetKey(scan,false);
}
void CheckSlotSounds() {
    MenuSaveStore saves;XSaveData saved{};saved.Reset();saves.Set("1P_SLOT0",&saved,sizeof(saved));
    XApplication app(Bitmap,nullptr,nullptr,saves);app.FrameMove(1);
    MenuKey(app,0x1c);AdvanceMenu(app);AdvanceMenu(app);
    auto* sound=app.GetSoundList();sound->TakeTestSounds();
    const auto check=[&](std::initializer_list<WORD> expected){assert(sound->TakeTestSounds()==std::vector<WORD>(expected));};
    MenuKey(app,0xd3);check({0x282}); // Request deletion of occupied slot.
    MenuKey(app,0xcb);check({0xec});app.FrameMove(1);
    MenuKey(app,0xcb);check({}); // Already on the left: no false movement sound.
    MenuKey(app,0xcd);check({0xec});
    MenuKey(app,0x01);check({0xed});
    MenuKey(app,0xd3);check({0x282});
    MenuKey(app,0xcb);check({0xec});
    MenuKey(app,0x1c);check({0x284});
    assert(!saves.Get("1P_SLOT0",&saved,sizeof(saved)));
    MenuKey(app,0xd0);check({0xec});
    MenuKey(app,0xd3);check({0x283}); // Cannot delete an empty slot.
    MenuKey(app,0x1c);check({0xed}); // Selecting an empty slot is a normal confirmation.
    AdvanceMenu(app);assert(app.CurrentScreen()==XApplication::START_SELLEVEL);
}
void CheckLevelMusic() {
    magebros::vulkan::LevelData level;level.cells.resize(5);
    for(int world=0;world<4;++world){level.world=world;assert(magebros::vulkan::MusicForLevel(level)==world+1);
      for(char boss:{'6','7','8','9'}){level.cells[2].object=boss;assert(magebros::vulkan::MusicForLevel(level)==5);}
      level.cells[2].object='-';
    }
}
void CheckMenus(bool existingSave) {
    {std::lock_guard<std::mutex> lock(midiMutex);midiCommands.clear();holdMidiOpen=existingSave;}
    MenuSaveStore saves;
    if(existingSave){XSaveData saved{};saved.Reset();saved.heroStatusA.magicLevel=3;saved.heroStatusA.wandType=4;saves.Set("1P_SLOT0",&saved,sizeof(saved));}
    XApplication app(Bitmap,nullptr,nullptr,saves);app.FrameMove(1);
    if(existingSave){
        std::unique_lock<std::mutex> lock(midiMutex);
        assert(midiChanged.wait_for(lock,std::chrono::seconds(3),[&]{return std::any_of(midiCommands.begin(),midiCommands.end(),[](const auto& command){return command.rfind("open ",0)==0;});}));
    }else MidiBarrier(*app.GetMidiList());
    MenuKey(app,0x1c);AdvanceMenu(app);assert(app.CurrentScreen()==XApplication::START_SELSLOT);AdvanceMenu(app);
    MenuKey(app,0x1c);AdvanceMenu(app);assert(app.CurrentScreen()==XApplication::START_SELLEVEL);AdvanceMenu(app);
    {std::lock_guard<std::mutex> lock(midiMutex);holdMidiOpen=false;}
    midiChanged.notify_all();MidiBarrier(*app.GetMidiList());
    // A new game and an existing slot both keep the same title track playing.
    assert(OpenedTracks().size()==1&&OpenedTracks().front().find("Music01.mid")!=std::string::npos);
    if(existingSave)assert(app.GetHeroStatus(1).magicLevel==3&&app.GetHeroStatus(1).wandType==4);

    app.singlePlayer=false;auto* display=app.GetStatusDisplay();display->InitForSelLevel();
    const auto statusImage=[&]{IDirectDrawSurface7 target(MenuBitmap{640,480,std::vector<std::uint32_t>(640u*480u,0xff202020u)});display->Render(&target);return target.bitmap.pixels;};
    const auto first=statusImage();for(int i=0;i<15;++i)display->ProcessFrame();assert(statusImage()==first);
    display->ProcessFrame();const auto second=statusImage();assert(second!=first);
    // Check each player's heart region, so a static second-player HUD fails.
    for(int labelX:{0x1ec,0x12e}){
        const int x0=labelX+Bitmap(labelX==0x1ec?0x19b:0x19c).width+4;bool changed=false;
        for(int y=5;y<28;++y)for(int x=x0;x<(std::min)(640,x0+90);++x)
            if(first[static_cast<std::size_t>(y)*640+x]!=second[static_cast<std::size_t>(y)*640+x])changed=true;
        assert(changed);
    }
    for(int i=0;i<48;++i)display->ProcessFrame();assert(statusImage()==first);
    display->ProcessFrame();display->InitForSelLevel();assert(statusImage()==first);

    app.GetMidiList()->Play(2);MidiBarrier(*app.GetMidiList());
    assert(OpenedTracks().back().find("Music03.mid")!=std::string::npos);
    app.SetState(XApplication::START_SELLEVEL);app.FrameMove(1);MidiBarrier(*app.GetMidiList());
    assert(OpenedTracks().size()==3&&OpenedTracks().back().find("Music01.mid")!=std::string::npos);
}
void CheckMp3Fallback() {
    {std::lock_guard<std::mutex> lock(midiMutex);midiCommands.clear();failMp3Open=true;}
    MenuSaveStore saves;XApplication app(Bitmap,nullptr,nullptr,saves);
    auto* midi=app.GetMidiList();midi->SetEnhancedMusicDirectory(L"C:\\Enhanced\\music");
    midi->Play(1);MidiBarrier(*midi);
    auto tracks=OpenedTracks();assert(tracks.size()==2&&tracks[0].find("Music02.mp3")!=std::string::npos&&tracks[1].find("Music02.mid")!=std::string::npos);
    {std::lock_guard<std::mutex> lock(midiMutex);failMp3Open=false;}
    midi->Play(2);MidiBarrier(*midi);tracks=OpenedTracks();
    assert(tracks.size()==3&&tracks.back().find("Music03.mp3")!=std::string::npos);
    midi->Stop();midi->Play(0);MidiBarrier(*midi);
    tracks=OpenedTracks();assert(tracks.size()==4&&tracks.back().find("Music01.mp3")!=std::string::npos);
}
magebros::vulkan::LevelData Flat(int world=0,int level=0,bool shop=false) {
    magebros::vulkan::LevelData map;map.world=world;map.level=level;map.walls.assign(20,'-');map.cells.resize(100);
    for(auto& cell:map.cells){cell.floor='0';cell.object='-';}
    if(shop)map.cells[5].object='S';return map;
}
void Tick(legacy::Runtime& runtime,int count) {while(count--){runtime.BeginFrame();runtime.Tick();}}
void Key(legacy::Runtime& runtime,int key) {runtime.SetKey(key,true);Tick(runtime,1);runtime.SetKey(key,false);Tick(runtime,1);}
void EnterShop(legacy::Runtime& runtime) {
    for(int i=0;i<400&&!runtime.ShopActive();++i)Tick(runtime,1);
    assert(runtime.ShopActive());Tick(runtime,45);
}
std::array<legacy::XHeroStatus,2> Statuses() {
    std::array<legacy::XHeroStatus,2> result{};result[0].gold=2000;result[0].life=4;
    result[1].gold=321;result[1].magicLevel=2;result[1].wandType=5;return result;
}
void CheckShopSounds() {
    legacy::Runtime runtime(Flat(0,0,true),true,Statuses());EnterShop(runtime);
    legacy::ObjectProbe::Camera(runtime,2000);runtime.TakeSounds();
    Key(runtime,0xc8);assert(runtime.TakeSounds()==std::vector<WORD>({0xec}));
    Key(runtime,0x1c);assert(runtime.TakeSounds()==std::vector<WORD>({0xed}));
    Key(runtime,0x01);assert(runtime.TakeSounds()==std::vector<WORD>({0xed}));
}
void CheckShopOffers() {
    const int type[4][2]={{3,1},{1,4},{4,2},{2,5}},price[4][2]={{200,300},{200,300},{300,400},{400,500}};
    for(int world=0;world<4;++world)for(int item=0;item<2;++item){
        legacy::Runtime runtime(Flat(world,0,true),true,Statuses());EnterShop(runtime);
        Key(runtime,0xc8);if(item)Key(runtime,0xcd);Key(runtime,0x1c);
        assert(runtime.Status(0).wandType==type[world][item]&&runtime.Status(0).gold==2000-price[world][item]);
        Key(runtime,0x1c);assert(runtime.Status(0).gold==2000-price[world][item]);
    }
}
void CheckProgress() {
    MenuSaveStore saves;
    {
        XApplication app(Bitmap,nullptr,nullptr,saves);app.saveSlotNo=0;
        legacy::Runtime runtime(Flat(0,0,true),true,Statuses());EnterShop(runtime);
        Key(runtime,0xc8);Key(runtime,0x1c);assert(runtime.Status(0).wandType==3&&runtime.Status(0).gold==1800);
        Key(runtime,0xc8);Key(runtime,0xcd); // Magic potion, even with full MP.
        for(int level=1;level<=7;++level){Key(runtime,0x1c);assert(runtime.Status(0).magicLevel==level&&runtime.Status(0).magicPoint==10);}
        Key(runtime,0x1c);assert(runtime.Status(0).magicLevel==7&&runtime.Status(0).gold==1100);
        Key(runtime,0xcb);Key(runtime,0x1c);assert(runtime.Status(0).life==5&&runtime.Status(0).gold==1080);
        Key(runtime,0x1c);assert(runtime.Status(0).gold==1080);
        Key(runtime,0x01);Tick(runtime,39);assert(!runtime.ShopActive());
        Tick(runtime,20);assert(!runtime.ShopActive());
        app.GetLevelStatus().IncreaseLevel();magebros::vulkan::CommitGameplayProgress(app,runtime);
    }
    {
        XSaveData saved{};assert(saves.Get("1P_SLOT0",&saved,sizeof(saved))&&saved.Valid());
        assert(saved.levelStatus.currentLevel==1&&saved.heroStatusA.magicLevel==7&&saved.heroStatusA.wandType==3);
        assert(saved.heroStatusB.magicLevel==2&&saved.heroStatusB.wandType==5);
        XApplication app(Bitmap,nullptr,nullptr,saves);app.saveSlotNo=0;app.SetSaveData(saved);
        std::array<legacy::XHeroStatus,2> imported{};
        for(int i=0;i<2;++i)magebros::vulkan::CopyHeroProgress(imported[i],app.GetHeroStatus(i==0));
        legacy::Runtime next(Flat(0,1),true,imported);Tick(next,260);
        assert(next.Status(0).magicLevel==7&&next.Status(0).wandType==3);
        next.TriggerEscapeDeath();for(int i=0;i<400&&!next.Failed();++i)Tick(next,1);assert(next.Failed());
        magebros::vulkan::CommitGameplayProgress(app,next);next.Restart();
        assert(next.Status(0).magicLevel==7&&next.Status(0).wandType==3);
        assert(saves.Get("1P_SLOT0",&saved,sizeof(saved))&&saved.heroStatusA.magicLevel==7&&saved.heroStatusA.wandType==3);
        for(int world=0;world<3;++world){app.GetLevelStatus().currentWorld=world;app.GetLevelStatus().currentLevel=9;app.GetLevelStatus().IncreaseWorld();magebros::vulkan::CommitGameplayProgress(app,next);}
        assert(saves.Get("1P_SLOT0",&saved,sizeof(saved))&&saved.levelStatus.maxSelWorld==3&&saved.levelStatus.currentWorld==3);
        assert(saved.heroStatusA.magicLevel==7&&saved.heroStatusA.wandType==3);
        app.GetLevelStatus().currentLevel=9;
        app.GetLevelStatus().IncreaseWorld();
        magebros::vulkan::CommitGameplayProgress(app,next);
        assert(saves.Get("1P_SLOT0",&saved,sizeof(saved))&&saved.Valid());
        assert(saved.levelStatus.bossDefeated[3]==1&&saved.levelStatus.currentWorld==0&&
               saved.levelStatus.currentLevel==0&&saved.levelStatus.maxSelWorld==3);
        assert(saved.heroStatusA.magicLevel==7&&saved.heroStatusA.wandType==3);
    }
}
} // namespace

extern "C" unsigned long mciSendStringA(const char* command,char*,unsigned int,HWND) {
    std::unique_lock<std::mutex> lock(midiMutex);midiCommands.emplace_back(command);midiChanged.notify_all();
    if(std::string(command).rfind("open ",0)==0)midiChanged.wait(lock,[]{return !holdMidiOpen;});
    if(failMp3Open&&std::string(command).find("type mpegvideo")!=std::string::npos)return 1;
    return 0;
}
extern "C" UINT mciGetDeviceIDA(const char*) {return 1;}

int main() {
    CheckSlotSounds();CheckLevelMusic();CheckMenus(false);CheckMenus(true);CheckMp3Fallback();CheckShopSounds();CheckShopOffers();CheckProgress();
    std::cout<<"PASS: animated selection hearts; uninterrupted title/slot/level music; 8 shop offers; permanent magic upgrades; level, death, save reload and world progress\n";
}
