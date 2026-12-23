#include "recovered_settings.hpp"
namespace recovered_settings_detail { JREGISTERINFO* register_info=nullptr; }
using namespace recovered_settings_detail;
// Original 0x0045b2a0. Registry errors leave the zero-initialized defaults.
void LoadRegisterInfo(const char* key){
    if(register_info){delete register_info;register_info=nullptr;}
    register_info=new JREGISTERINFO;*register_info={};
    {
        JWinReg reg;
        reg.Create(HKEY_CURRENT_USER,JString(key));
        reg.GetByte(JString("DisplayFPS"),register_info->displayFPS);
        reg.GetByte(JString("DisableJoystick"),register_info->disableJoystick);
        reg.GetByte(JString("DisableStartupVideo"),register_info->disableStartupVideo);
    }
    _CheckRegistrationKey();
}
// Original 0x0045b3e0. This build writes the two settings, not the regKey string.
void SaveRegisterInfo(const char* key){
    if(!register_info)return;
    JString registration(register_info->regKey);registration.Strip(JString::BOTH,' ');
    JWinReg reg;reg.Create(HKEY_CURRENT_USER,JString(key));
    reg.SetByte(JString("DisplayFPS"),register_info->displayFPS);
    reg.SetByte(JString("DisableJoystick"),register_info->disableJoystick);
    reg.SetByte(JString("DisableStartupVideo"),register_info->disableStartupVideo);
}
// Original 0x0045b500.
void DeleteRegisterInfo(){if(register_info){delete register_info;register_info=nullptr;}}
// Original 0x0045b5a0. Constant TRUE is already present in the supplied binary.
int RegInfo_Registered(){return 1;}
// Original 0x0045b5b0 / 0x0045b5d0 / 0x0045b5f0 / 0x0045b610.
int RegInfo_GetDisplayFPS(){return register_info?register_info->displayFPS:0;}
int RegInfo_GetDisableJoystick(){return register_info?register_info->disableJoystick:0;}
int RegInfo_GetDisableStartupVideo(){return register_info?register_info->disableStartupVideo:0;}
void RegInfo_SetDisplayFPS(int value){if(register_info)register_info->displayFPS=static_cast<BYTE>(value);}
void RegInfo_SetDisableJoystick(int value){if(register_info)register_info->disableJoystick=static_cast<BYTE>(value);}
void RegInfo_SetDisableStartupVideo(int value){if(register_info)register_info->disableStartupVideo=static_cast<BYTE>(value);}
// Original 0x0045b7c0. No key computation occurs in this particular EXE.
void _CheckRegistrationKey(){if(register_info)register_info->registered=1;}
