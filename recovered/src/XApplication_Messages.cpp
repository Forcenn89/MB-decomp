#include "recovered_services.hpp"

// Original 0x00427320.
LRESULT XApplication::MsgProc(HWND window,UINT message,WPARAM w,LPARAM l){
    if(message==0x112&&w==0xf100)return 0;
    if(message==0x3b9&&w==1&&midiList)midiList->Replay(static_cast<DWORD>(l));
    if(message==0x100&&w==0x50)PostMessageA(m_hWnd,0x111,0x9c44,0);
    if(message==0x1c){
        if(w==1){
            if(midiList)midiList->Resume();
            if(dinput){dinput->SetAcquireKeyboard(TRUE);dinput->SetAcquireJoystick(TRUE);}
        }else{
            if(midiList)midiList->Pause();
            if(dinput){dinput->SetAcquireKeyboard(FALSE);dinput->SetAcquireJoystick(FALSE);}
        }
    }
    return CD3DApplication::MsgProc(window,message,w,l);
}
