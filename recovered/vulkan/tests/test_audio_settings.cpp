#include "../menu/file_saves.hpp"
#include "bitmap_assets.hpp"
#include <cassert>
#include <iostream>
extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*){return 1;}
int main(int argc,char** argv){
 assert(argc==2);const std::filesystem::path dir=argv[1];
 MenuSaveStore saves(magebros::vulkan::FileSaveBackend(dir));
 XSaveData data{};data.Reset();
 {
  XApplication app([](WORD id){return LoadBitmapAsset<MenuBitmap>(id);},nullptr,nullptr,saves);
  app.saveSlotNo=0;app.SetSaveData(data);assert(app.GetMusicVolume()==100);
  app.DoSaveData();assert(app.SetMusicVolume(30));
  app.saveSlotNo=1;app.SetSaveData(data);assert(app.GetMusicVolume()==100);
  app.DoSaveData();assert(app.SetMusicVolume(70));
  app.saveSlotNo=0;app.SetSaveData(data);assert(app.GetMusicVolume()==30);
  app.singlePlayer=false;app.SetSaveData(data);assert(app.GetMusicVolume()==100);
  app.DoSaveData();assert(app.SetMusicVolume(0));
 }
 MenuSaveStore reopened(magebros::vulkan::FileSaveBackend(dir));int volume=-1;
 assert(reopened.GetMusicVolume("1P_SLOT0",volume)&&volume==30);
 assert(reopened.GetMusicVolume("1P_SLOT1",volume)&&volume==70);
 assert(reopened.GetMusicVolume("2P_SLOT0",volume)&&volume==0);
 assert(!reopened.SetMusicVolume("1P_SLOT0",101));assert(!reopened.TakeError().empty());
 assert(reopened.GetMusicVolume("1P_SLOT0",volume)&&volume==30);
 assert(reopened.Remove("1P_SLOT0"));assert(!std::filesystem::exists(dir/"1P_SLOT0.audio"));
 assert(!reopened.GetMusicVolume("1P_SLOT0",volume)&&volume==100);
 std::ofstream(dir/"1P_SLOT1.audio",std::ios::trunc)<<"bad";
 assert(!reopened.GetMusicVolume("1P_SLOT1",volume)&&volume==100);
 std::cout<<"PASS: slot-specific music volume, restart, mute, deletion and old/damaged saves\n";
}
