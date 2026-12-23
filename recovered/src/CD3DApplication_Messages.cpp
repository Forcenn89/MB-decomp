#include "recovered_services.hpp"

// Original 0x004d0a10. Shared nesting counter, including its DWORD wraparound.
namespace recovered_window_detail { DWORD pause_count=0; }

// Original 0x00410a50.
void CD3DApplication::Pause(BOOL pause){
    using namespace recovered_window_detail;
    pause_count+=pause?1u:static_cast<DWORD>(-1);
    m_bReady=pause_count==0;
    if(pause&&pause_count==1){
        if(m_pFramework)m_pFramework->FlipToGDISurface(TRUE);
        if(m_bFrameMoving)m_dwStopTime=timeGetTime();
    }
    if(pause_count==0&&m_bFrameMoving)m_dwBaseTime+=timeGetTime()-m_dwStopTime;
}

// Original 0x00410d00. Even after EndDialog the original returns FALSE for
// WM_COMMAND; only WM_INITDIALOG returns TRUE.
INT_PTR CALLBACK AboutProc(HWND window,UINT message,WPARAM w,LPARAM){
    if(message==0x111&&((w&0xffffu)==1||(w&0xffffu)==2))EndDialog(window,1);
    return message==0x110?TRUE:FALSE;
}

// Original 0x00410480. Message and command values follow the PE jump tables.
LRESULT CD3DApplication::MsgProc(HWND window,UINT message,WPARAM w,LPARAM l){
    switch(message){
    case 0x0f: // WM_PAINT
        if(m_pFramework&&!m_bReady){
            if(m_pDeviceInfo->bWindowed)m_pFramework->ShowFrame();
            else m_pFramework->FlipToGDISurface(TRUE);
        }
        break;
    case 0x03: // WM_MOVE; signed 16-bit client coordinates
        if(m_pFramework&&m_bActive&&m_bReady&&m_pDeviceInfo->bWindowed)
            m_pFramework->Move(static_cast<short>(l&0xffff),static_cast<short>((static_cast<DWORD>(l)>>16)&0xffff));
        break;
    case 0x05: // WM_SIZE
        m_bActive=!(w==4||w==1);
        if(m_bActive&&m_bReady&&m_pDeviceInfo->bWindowed){
            m_bReady=FALSE;
            if(FAILED(Change3DEnvironment()))return 0;
            m_bReady=TRUE;
        }
        break;
    case 0x20:
        if(m_bActive&&m_bReady&&!m_pDeviceInfo->bWindowed){SetCursor(nullptr);return 1;}
        break;
    case 0x211: Pause(TRUE);break;
    case 0x212: Pause(FALSE);break;
    case 0x231:
        if(m_bFrameMoving)m_dwStopTime=timeGetTime();
        break;
    case 0x232:
        if(m_bFrameMoving)m_dwBaseTime+=timeGetTime()-m_dwStopTime;
        break;
    case 0x84:
        if(!m_pDeviceInfo->bWindowed)return 1;
        break;
    case 0x218:
        if(w==0)return OnQuerySuspend(static_cast<DWORD>(l));
        if(w==7)return OnResumeSuspend(static_cast<DWORD>(l));
        break;
    case 0x112:
        if((w==0xf030||w==0xf000||w==0xf010||w==0xf170)&&!m_pDeviceInfo->bWindowed)return 1;
        break;
    case 0x111:
        switch(w&0xffffu){
        case 0x9c44:
            m_bFrameMoving=!m_bFrameMoving;
            if(m_bFrameMoving)m_dwBaseTime+=timeGetTime()-m_dwStopTime;
            else m_dwStopTime=timeGetTime();
            break;
        case 0x9c45:
            if(!m_bFrameMoving)m_dwBaseTime+=timeGetTime()-(m_dwStopTime+100u);
            m_dwStopTime=timeGetTime();m_bFrameMoving=FALSE;m_bSingleStep=TRUE;
            break;
        case 0x9c42:
            if(m_bActive&&m_bReady){
                Pause(TRUE);
                if(SUCCEEDED(D3DEnum_UserChangeDevice(&m_pDeviceInfo))&&FAILED(Change3DEnvironment()))return 0;
                Pause(FALSE);
            }
            return 0;
        case 0x9c43:
            if(m_bActive&&m_bReady){
                m_bReady=FALSE;m_pDeviceInfo->bWindowed=!m_pDeviceInfo->bWindowed;
                if(FAILED(Change3DEnvironment()))return 0;
                m_bReady=TRUE;
            }
            return 0;
        case 0x9c41:
            Pause(TRUE);
            DialogBoxParamA(reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(GetWindowLongA(window,-6))),
                            MAKEINTRESOURCEA(143),window,AboutProc,0);
            Pause(FALSE);
            return 0;
        case 0x9c46: SendMessageA(window,0x10,0,0);return 0;
        }
        break;
    case 0x24:
        reinterpret_cast<LONG*>(l)[6]=100;reinterpret_cast<LONG*>(l)[7]=100;
        break;
    case 0x10: DestroyWindow(window);return 0;
    case 0x02: Cleanup3DEnvironment();PostQuitMessage(0);return 0;
    }
    return DefWindowProcA(window,message,w,l);
}
