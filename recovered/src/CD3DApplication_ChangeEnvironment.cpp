#include "recovered_services.hpp"

namespace recovered_window_detail {
// Original storage: 0x004ce000, 0x004d09fc, 0x004d0a00.
BOOL previous_windowed=TRUE;
LONG saved_style=0;
RECT saved_rect{};
}

// Original 0x0040f4e0.
HRESULT CD3DApplication::Change3DEnvironment(){
    using namespace recovered_window_detail;
    DeleteDeviceObjects();
    HRESULT hr=m_pFramework->DestroyObjects();
    if(FAILED(hr)){
        DisplayFrameworkError(hr,1);SendMessageA(m_hWnd,0x10,0,0);return hr;
    }
    if(previous_windowed!=m_pDeviceInfo->bWindowed){
        if(m_pDeviceInfo->bWindowed){
            SetWindowLongA(m_hWnd,-16,saved_style);
            SetWindowPos(m_hWnd,reinterpret_cast<HWND>(static_cast<INT_PTR>(-2)),
                         saved_rect.left,saved_rect.top,saved_rect.right-saved_rect.left,
                         saved_rect.bottom-saved_rect.top,0x40);
        }else{
            saved_style=GetWindowLongA(m_hWnd,-16);
            GetWindowRect(m_hWnd,&saved_rect);
            SetWindowLongA(m_hWnd,-16,static_cast<LONG>(0x90080000u));
        }
        previous_windowed=m_pDeviceInfo->bWindowed;
    }
    hr=Initialize3DEnvironment();
    if(FAILED(hr)){
        DisplayFrameworkError(hr,1);SendMessageA(m_hWnd,0x10,0,0);return hr;
    }
    if(!m_bFrameMoving){
        m_bSingleStep=TRUE;m_dwBaseTime+=timeGetTime()-m_dwStopTime;
        m_dwStopTime=timeGetTime();
    }
    return S_OK;
}

// Original 0x0040f7e0. FinalCleanup occurs only inside the framework branch.
void CD3DApplication::Cleanup3DEnvironment(){
    m_bActive=FALSE;m_bReady=FALSE;
    if(m_pFramework){
        DeleteDeviceObjects();
        if(m_pFramework){delete m_pFramework;m_pFramework=nullptr;}
        FinalCleanup();
    }
    D3DEnum_FreeResources();
}
