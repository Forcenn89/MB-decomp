#include "recovered_services.hpp"
// Original 0x00415e10, 143 bytes. Screen rectangle deliberately uninitialized.
CD3DFramework7::CD3DFramework7(){
    m_hWnd=nullptr;m_bIsFullscreen=FALSE;m_bIsStereo=FALSE;
    m_dwRenderWidth=0;m_dwRenderHeight=0;
    m_pddsFrontBuffer=nullptr;m_pddsBackBuffer=nullptr;
    m_pddsBackBufferLeft=nullptr;m_pddsZBuffer=nullptr;
    m_pd3dDevice=nullptr;m_pDD=nullptr;m_pD3D=nullptr;m_dwDeviceMemType=0;
}
// Original 0x00415ea0.
CD3DFramework7::~CD3DFramework7(){DestroyObjects();}
DWORD CD3DFramework7::GetRenderWidth()const{return m_dwRenderWidth;}  // 0x00415ef0
DWORD CD3DFramework7::GetRenderHeight()const{return m_dwRenderHeight;} // 0x00415f10
IDirect3DDevice7* CD3DFramework7::GetD3DDevice(){return m_pd3dDevice;} // 0x00411150
IDirect3D7* CD3DFramework7::GetDirect3D(){return m_pD3D;}             // 0x00411170
IDirectDraw7* CD3DFramework7::GetDirectDraw(){return m_pDD;}          // 0x00411190
IDirectDrawSurface7* CD3DFramework7::GetRenderSurface(){return m_pddsBackBuffer;} // 0x004111b0
IDirectDrawSurface7* CD3DFramework7::GetRenderSurfaceLeft(){return m_pddsBackBufferLeft;} // 0x004111d0
