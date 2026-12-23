#include "recovered_services.hpp"
// Original 0x00415a60. Return value is intentionally ignored by original wrapper.
HRESULT CD3DFramework7::RestoreSurfaces(){m_pDD->RestoreAllSurfaces();return S_OK;}
// Original 0x00415a90.
HRESULT CD3DFramework7::ShowFrame(){
    if(!m_pddsFrontBuffer)return static_cast<HRESULT>(0x8200000fu);
    if(m_bIsFullscreen)
        return m_pddsFrontBuffer->Flip(nullptr,m_bIsStereo?0x11u:1u);
    return m_pddsFrontBuffer->Blt(&m_rcScreenRect,m_pddsBackBuffer,nullptr,0x01000000u,nullptr);
}
// Original 0x00415b20.
HRESULT CD3DFramework7::FlipToGDISurface(BOOL bDrawFrame){
    if(m_pDD&&m_bIsFullscreen){
        m_pDD->FlipToGDISurface();
        if(bDrawFrame){DrawMenuBar(m_hWnd);RedrawWindow(m_hWnd,nullptr,nullptr,0x400);}
    }
    return S_OK;
}
// Original 0x00415b80. Equality with 1 preserved rather than general truth test.
void CD3DFramework7::Move(int x,int y){
    if(m_bIsFullscreen==TRUE)return;
    SetRect(&m_rcScreenRect,x,y,x+m_dwRenderWidth,y+m_dwRenderHeight);
}
// Original 0x00415c90. Preserve release order and the two observed refcount checks.
HRESULT CD3DFramework7::DestroyObjects(){
    DWORD drawRefs=0,deviceRefs=0;
    if(m_pDD)m_pDD->SetCooperativeLevel(m_hWnd,8);
    if(m_pd3dDevice)deviceRefs=m_pd3dDevice->Release();
    m_pd3dDevice=nullptr;
    if(m_pddsBackBuffer){m_pddsBackBuffer->Release();m_pddsBackBuffer=nullptr;}
    if(m_pddsBackBufferLeft){m_pddsBackBufferLeft->Release();m_pddsBackBufferLeft=nullptr;}
    if(m_pddsZBuffer){m_pddsZBuffer->Release();m_pddsZBuffer=nullptr;}
    if(m_pddsFrontBuffer){m_pddsFrontBuffer->Release();m_pddsFrontBuffer=nullptr;}
    if(m_pD3D){m_pD3D->Release();m_pD3D=nullptr;}
    if(m_pDD)drawRefs=m_pDD->Release();
    m_pDD=nullptr;
    return drawRefs==0&&deviceRefs==0?S_OK:static_cast<HRESULT>(0x8200000cu);
}
