#include "recovered_enumeration.hpp"
#include "recovered_settings.hpp"
#ifndef MAGEBROS_ANALYSIS_TEST
#include <shellapi.h>
#endif
namespace recovered_dialog_detail {
D3DEnum_DeviceInfo** selected_device=nullptr;
LONG selected_index=0;
}

#ifndef MAGEBROS_ANALYSIS_TEST
namespace {
constexpr int kDisableIntroControl = 1030;

HWND CreateDisableIntroControl(HWND dialog) {
    HWND existing = GetDlgItem(dialog, kDisableIntroControl);
    if (existing != nullptr)
        return existing;

    RECT rect{10, 153, 165, 165};
    if (!MapDialogRect(dialog, &rect))
        return nullptr;

    HWND control = CreateWindowExA(
        0, "BUTTON", "disable intro",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
        dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDisableIntroControl)),
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrA(dialog, GWLP_HINSTANCE)),
        nullptr);
    if (control != nullptr) {
        HWND fps = GetDlgItem(dialog, 1015);
        if (fps != nullptr) {
            const WPARAM font = static_cast<WPARAM>(
                SendMessageA(fps, WM_GETFONT, 0, 0));
            SendMessageA(control, WM_SETFONT, font, TRUE);
        }
    }
    return control;
}
} // namespace
#endif

// Original 0x00411e60. Registered text is empty in this particular EXE.
void UpdateDialogControls(HWND dialog,D3DEnum_DeviceInfo* current){
    D3DEnum_DeviceInfo* devices;DWORD count;
    D3DEnum_GetDevices(&devices,&count);
    HWND combo=GetDlgItem(dialog,1000);
    HWND fps=GetDlgItem(dialog,1015);
    HWND joystick=GetDlgItem(dialog,1029);
    HWND intro=nullptr;
#ifndef MAGEBROS_ANALYSIS_TEST
    intro=GetDlgItem(dialog,1030);
#endif
    HWND registration=GetDlgItem(dialog,1022);
    if(fps)SendMessageA(fps,0xf1,RegInfo_GetDisplayFPS(),0);
    if(joystick)SendMessageA(joystick,0xf1,RegInfo_GetDisableJoystick(),0);
    if(intro)SendMessageA(intro,0xf1,RegInfo_GetDisableStartupVideo(),0);
    if(registration)SetWindowTextA(registration,RegInfo_Registered()?"":"UNREGISTERED");
    SendMessageA(combo,0x14b,0,0);
    for(DWORD i=0;i<count;++i){
        auto* device=devices+i;
        LRESULT index=SendMessageA(combo,0x143,0,reinterpret_cast<LPARAM>(device));
        if(device==current)SendMessageA(combo,0x14e,static_cast<WPARAM>(index),0);
    }
}

// Original 0x00411fa0. Settings update precedes both OK and Cancel; Cancel
// preserves the output device pointer but does not roll the two settings back.
INT_PTR CALLBACK ChangeDeviceProc(HWND dialog,UINT message,WPARAM w,LPARAM l){
    using namespace recovered_dialog_detail;
    HWND combo=GetDlgItem(dialog,1000);
    HWND fps=GetDlgItem(dialog,1015);
    HWND joystick=GetDlgItem(dialog,1029);
    D3DEnum_DeviceInfo* devices;DWORD count;
    D3DEnum_GetDevices(&devices,&count);
    if(message==0x110){
        selected_device=reinterpret_cast<D3DEnum_DeviceInfo**>(l);
        if(!selected_device)return FALSE;
#ifndef MAGEBROS_ANALYSIS_TEST
        CreateDisableIntroControl(dialog);
#endif
        UpdateDialogControls(dialog,*selected_device);
        selected_index=combo?static_cast<LONG>(SendMessageA(combo,0x147,0,0)):0;
        return TRUE;
    }
    if(message!=0x111)return FALSE;
    int display=fps?static_cast<int>(SendMessageA(fps,0xf0,0,0)):0;
    int disable=joystick?static_cast<int>(SendMessageA(joystick,0xf0,0,0)):0;
    int intro=0;
    HWND introControl=nullptr;
#ifndef MAGEBROS_ANALYSIS_TEST
    introControl=GetDlgItem(dialog,1030);
    if(introControl)intro=static_cast<int>(SendMessageA(introControl,0xf0,0,0));
#endif
    RegInfo_SetDisplayFPS(display);RegInfo_SetDisableJoystick(disable);
    if(introControl)RegInfo_SetDisableStartupVideo(intro);
    const WORD command=static_cast<WORD>(w&0xffffu);
    if(command==1){*selected_device=devices+selected_index;EndDialog(dialog,1);return TRUE;}
    if(command==2){EndDialog(dialog,2);return TRUE;}
    if(((w>>16)&0xffffu)==9){
        if(command==1000)selected_index=combo?static_cast<LONG>(SendMessageA(combo,0x147,0,0)):0;
    }else if(command==1021){
        // This command has no further operation in the supplied binary.
    }else if(command==1028){
        JString path=ConvertToFullPath(JString("Manual_E.htm"),0);
        ShellExecuteA(nullptr,"open",path.c_str(),nullptr,nullptr,1);
    }
    UpdateDialogControls(dialog,devices+selected_index);
    return TRUE;
}
