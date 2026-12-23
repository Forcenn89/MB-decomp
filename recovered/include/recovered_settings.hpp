#pragma once
#include "recovered_map.hpp"
struct JREGISTERINFO {
    char regKey[40];
    int registered;
    BYTE displayFPS,disableJoystick,disableStartupVideo;
};
class JWinReg {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct SettingsTestAccess;
#endif
public:
    JWinReg();
    virtual ~JWinReg();
    int Create(HKEY,const JString&);
    int Open(HKEY,const JString&);
    int Close();
    int SetString(const JString&,const JString&);
    int GetString(const JString&,JString&);
    int SetBinary(const JString&, const unsigned char*, unsigned long);
    int GetBinary(const JString&,unsigned char*,unsigned long);
    int DeleteValue(const JString&);
    int SetByte(const JString&,const BYTE&);
    int GetByte(const JString&,BYTE&);
    int SetDWord(const JString&,const DWORD&);
    int GetDWord(const JString&,DWORD&);
private:
    HKEY currentKey;
};
void LoadRegisterInfo(const char*);
void SaveRegisterInfo(const char*);
void DeleteRegisterInfo();
void _CheckRegistrationKey();
void DoRegister(HWND parent);
BOOL CALLBACK _ChangeRegisterProc(HWND dialog, UINT message, WPARAM wParam,
                                  LPARAM lParam);
HRESULT _ExecuteRgisterDialog(HWND parent, JREGISTERINFO* info);
int RegInfo_Registered();
int RegInfo_GetDisplayFPS();
int RegInfo_GetDisableJoystick();
int RegInfo_GetDisableStartupVideo();
void RegInfo_SetDisplayFPS(int);
void RegInfo_SetDisableJoystick(int);
void RegInfo_SetDisableStartupVideo(int);
namespace recovered_settings_detail {
extern JREGISTERINFO* register_info; // original global pointer VA 0x004d76c8
}
namespace recovered_dialog_detail {
extern D3DEnum_DeviceInfo** selected_device; // original static VA 0x004d69cc
extern LONG selected_index; // original static VA 0x004d69d0
}
static_assert(sizeof(JREGISTERINFO)==48,"PDB JREGISTERINFO");
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JWinReg)==8,"PDB JWinReg");
#endif
