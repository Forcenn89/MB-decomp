#include "recovered_services.hpp"
#include "startup_diagnostics.hpp"

// Original 0x00410000, 884 bytes. Keep the original API call order, including
// calls whose return values were ignored. strCmdLine is unused by this body.
HRESULT CD3DApplication::Create(HINSTANCE hInst,LPSTR strCmdLine) {
    (void)strCmdLine;
    startup_diagnostics::Mark("graphics.enumeration.begin");
    HRESULT hr=D3DEnum_EnumerateDevices(m_fnConfirmDevice);
    startup_diagnostics::Mark("graphics.enumeration.end");
    if(FAILED(hr)){DisplayFrameworkError(hr,1);return hr;}
    DWORD flags=m_bStartHEL?1u:0u;
    flags|=m_bStartFullScreen?2u:0u;
    hr=D3DEnum_SelectDefaultDevice(&m_pDeviceInfo,flags);
    if(FAILED(hr)){DisplayFrameworkError(hr,1);return hr;}
    startup_diagnostics::Mark("graphics.launcher.open");
    if(FAILED(D3DEnum_UserChangeDeviceOnDesktop(&m_pDeviceInfo)))
        return static_cast<HRESULT>(0x80004005u);
    startup_diagnostics::Mark("graphics.launcher.closed");
    hr=OneTimeSceneInit();
    startup_diagnostics::Mark("graphics.textures.loaded");
    if(FAILED(hr)){DisplayFrameworkError(hr,1);return hr;}
    m_pFramework=new CD3DFramework7;
    if(!m_pFramework){
        DisplayFrameworkError(static_cast<HRESULT>(0x8007000eu),1);
        return static_cast<HRESULT>(0x8007000eu);
    }
    WNDCLASSA wc{};
    wc.style=0;wc.lpfnWndProc=WndProc;wc.cbClsExtra=0;wc.cbWndExtra=0;
    wc.hInstance=hInst;
    wc.hIcon=LoadIconA(hInst,MAKEINTRESOURCEA(101));
    wc.hCursor=LoadCursorA(nullptr,MAKEINTRESOURCEA(32512));
    wc.hbrBackground=reinterpret_cast<HBRUSH>(GetStockObject(0));
    wc.lpszMenuName=nullptr;wc.lpszClassName=m_strWinClassName;
    RegisterClassA(&wc);
    const DWORD style=0x90000000u;
    m_hWnd=CreateWindowExA(0,m_strWinClassName,m_strWindowTitle,style,
        static_cast<int>(0x80000000u),static_cast<int>(0x80000000u),0,0,
        nullptr,nullptr,hInst,nullptr);
    UpdateWindow(m_hWnd);
    startup_diagnostics::Mark("graphics.window.created");
    RECT rect;
    SetRect(&rect,0,0,m_wScreenWidth,m_wScreenHeight);
    BOOL hasMenu=GetMenu(m_hWnd)?TRUE:FALSE;
    DWORD extendedStyle=static_cast<DWORD>(GetWindowLongA(m_hWnd,-20));
    DWORD actualStyle=static_cast<DWORD>(GetWindowLongA(m_hWnd,-16));
    AdjustWindowRectEx(&rect,actualStyle,hasMenu,extendedStyle);
    int width=rect.right-rect.left,height=rect.bottom-rect.top;
    int x=(GetSystemMetrics(0)-width)/2;
    int y=(GetSystemMetrics(1)-height)/2;
    SetWindowPos(m_hWnd,nullptr,x,y,width,height,0x54);
    startup_diagnostics::Mark("graphics.device.initialization.begin");
    hr=Initialize3DEnvironment();
    startup_diagnostics::Mark("graphics.device.initialization.end");
    if(FAILED(hr)){
        DisplayFrameworkError(hr,1);Cleanup3DEnvironment();
        return static_cast<HRESULT>(0x80004005u);
    }
    m_dwBaseTime=timeGetTime();m_dwLastFrameTime=timeGetTime();m_bReady=TRUE;
    return S_OK;
}

// Original 0x00410d60, 75 bytes.
LRESULT CALLBACK WndProc(HWND hWnd,UINT message,WPARAM wParam,LPARAM lParam){
    if(recovered_application_instance)
        return recovered_application_instance->MsgProc(hWnd,message,wParam,lParam);
    return DefWindowProcA(hWnd,message,wParam,lParam);
}
