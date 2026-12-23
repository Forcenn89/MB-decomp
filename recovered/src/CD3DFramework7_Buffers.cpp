#include "recovered_services.hpp"
// Original 0x00415130. Explicit numeric flags preserve observed SDK values.
HRESULT CD3DFramework7::CreateFullscreenBuffers(DDSURFACEDESC2* mode){
    SetRect(&m_rcScreenRect,0,0,mode->dwWidth,mode->dwHeight);
    m_dwRenderWidth=m_rcScreenRect.right-m_rcScreenRect.left;
    m_dwRenderHeight=m_rcScreenRect.bottom-m_rcScreenRect.top;
    DWORD modeFlags=0;
    if(m_dwRenderWidth==320&&m_dwRenderHeight==200&&mode->ddpfPixelFormat.dwRGBBitCount==8)modeFlags|=1u;
    if(FAILED(m_pDD->SetDisplayMode(m_dwRenderWidth,m_dwRenderHeight,
        mode->ddpfPixelFormat.dwRGBBitCount,mode->dwRefreshRate,modeFlags)))
        return static_cast<HRESULT>(0x8200000au);
    DDSURFACEDESC2 desc{};
    desc.dwSize=124;desc.dwFlags=0x21;desc.ddsCaps.dwCaps=0x2218;desc.dwBackBufferCount=1;
    if(m_bIsStereo){desc.ddsCaps.dwCaps|=0x4000;desc.ddsCaps.dwCaps2|=0x80000;}
    HRESULT hr=m_pDD->CreateSurface(&desc,&m_pddsFrontBuffer,nullptr);
    if(FAILED(hr))return static_cast<DWORD>(hr)==0x8876017cu?hr:static_cast<HRESULT>(0x82000008u);
    DDSCAPS2 backCaps{4,0,0,0};
    hr=m_pddsFrontBuffer->GetAttachedSurface(&backCaps,&m_pddsBackBuffer);
    if(FAILED(hr))return static_cast<HRESULT>(0x8200000bu);
    m_pddsBackBuffer->AddRef();
    if(m_bIsStereo){
        DDSCAPS2 leftCaps{0,0x80000,0,0};
        hr=m_pddsBackBuffer->GetAttachedSurface(&leftCaps,&m_pddsBackBufferLeft);
        if(FAILED(hr))return static_cast<HRESULT>(0x8200000bu);
        m_pddsBackBufferLeft->AddRef();
    }
    return S_OK;
}
// Original 0x00415400.
HRESULT CD3DFramework7::CreateWindowedBuffers(){
    GetClientRect(m_hWnd,&m_rcScreenRect);
    ClientToScreen(m_hWnd,reinterpret_cast<POINT*>(&m_rcScreenRect));
    ClientToScreen(m_hWnd,reinterpret_cast<POINT*>(&m_rcScreenRect.right));
    m_dwRenderWidth=m_rcScreenRect.right-m_rcScreenRect.left;
    m_dwRenderHeight=m_rcScreenRect.bottom-m_rcScreenRect.top;
    DDSURFACEDESC2 desc{};desc.dwSize=124;desc.dwFlags=1;desc.ddsCaps.dwCaps=0x200;
    HRESULT hr=m_pDD->CreateSurface(&desc,&m_pddsFrontBuffer,nullptr);
    if(FAILED(hr))return static_cast<DWORD>(hr)==0x8876017cu?hr:static_cast<HRESULT>(0x82000008u);
    IDirectDrawClipper* clipper;
    hr=m_pDD->CreateClipper(0,&clipper,nullptr);
    if(FAILED(hr))return static_cast<HRESULT>(0x82000009u);
    clipper->SetHWnd(0,m_hWnd);
    m_pddsFrontBuffer->SetClipper(clipper);
    if(clipper){clipper->Release();clipper=nullptr;}
    desc.dwFlags=7;desc.dwWidth=m_dwRenderWidth;desc.dwHeight=m_dwRenderHeight;
    desc.ddsCaps.dwCaps=0x2040;
    hr=m_pDD->CreateSurface(&desc,&m_pddsBackBuffer,nullptr);
    if(FAILED(hr))return static_cast<DWORD>(hr)==0x8876017cu?hr:static_cast<HRESULT>(0x8200000bu);
    return S_OK;
}
// Original 0x00415650. Preserve the original early-error paths and Release call.
HRESULT CD3DFramework7::CreateClipperForBackBuffer(){
    IDirectDrawClipper* clipper;
    HRESULT hr=m_pDD->CreateClipper(0,&clipper,nullptr);
    if(FAILED(hr))return static_cast<HRESULT>(0x8200000bu);
    struct {RGNDATAHEADER header;RECT rect;} region{};
    region.header.dwSize=32;region.header.iType=1;region.header.nCount=1;region.header.nRgnSize=16;
    region.header.rcBound.left=0;region.header.rcBound.top=0;
    region.header.rcBound.right=m_dwRenderWidth;region.header.rcBound.bottom=m_dwRenderHeight;
    region.rect=region.header.rcBound;
    hr=clipper->SetClipList(reinterpret_cast<RGNDATA*>(&region),0);
    if(FAILED(hr))return static_cast<HRESULT>(0x8200000bu);
    hr=m_pddsBackBuffer->SetClipper(clipper);
    if(FAILED(hr))return static_cast<HRESULT>(0x8200000bu);
    if(clipper){clipper->Release();clipper=nullptr;}
    return S_OK;
}
