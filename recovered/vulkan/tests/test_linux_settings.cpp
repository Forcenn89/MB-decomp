#include "../linux/settings.hpp"
#include <cassert>
#include <iostream>
using namespace magebros::vulkan;
int main(int argc,char** argv){
    assert(argc==2);
    const auto path=std::filesystem::path(argv[1]);
    std::filesystem::remove(path);
    auto initial=LoadLinuxSettings(path);
    assert(initial.resolution==kMenuSize);
    assert(initial.keyMapping.players[0].actions[0].keyboardScan==0xc8);
    initial.resolution={1920,1200};initial.fullscreen=true;
    initial.disableIntro=false;initial.smaa=true;initial.dynamicLights=true;
    initial.ambientOcclusion=true;initial.dynamicShadows=true;initial.hdTextures=false;
    initial.keyMapping.players[0].controllerSlot=3;
    initial.keyMapping.players[0].actions[0]={255,GamepadBindingType::XInputAxis,3};
    initial.keyMapping.players[1].actions[1]={0x1f,GamepadBindingType::XInputButton,12};
    assert(WriteLinuxSettings(path,initial));
    auto s=LoadLinuxSettings(path);
    assert(s.resolution==initial.resolution&&s.fullscreen&&!s.disableIntro&&s.smaa&&!s.fxaa);
    assert(s.dynamicLights&&s.ambientOcclusion&&s.dynamicShadows&&!s.hdTextures);
    assert(s.keyMapping.players[0].controllerSlot==3&&s.keyMapping.players[0].actions[0].gamepadCode==3);
    assert(s.keyMapping.players[1].actions[1].keyboardScan==0x1f&&s.keyMapping.players[1].actions[1].gamepadType==GamepadBindingType::None);
    s.fxaa=true;s.smaa=false;s.fullscreen=false;
    assert(WriteLinuxSettings(path,s));
    assert(LoadLinuxSettings(path).fxaa&&!LoadLinuxSettings(path).fullscreen);
    std::ofstream(path,std::ios::trunc)<<"resolution -1 999999\ncontroller 2 9\nbinding 9 9 0 0 0\naa 2\n";
    s=LoadLinuxSettings(path);assert(s.resolution==kMenuSize&&s.smaa);
    std::filesystem::remove(path);
    std::cout<<"PASS: Linux configuration read, update, gamepad/keyboard exclusivity and invalid values\n";
}
