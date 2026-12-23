#include "recovered_services.hpp"
#include "recovered_guids.hpp"

static bool recovered_guid_equal(const GUID& a,const GUID& b){
    const BYTE* x=reinterpret_cast<const BYTE*>(&a);
    const BYTE* y=reinterpret_cast<const BYTE*>(&b);
    for(int i=0;i<16;++i)if(x[i]!=y[i])return false;
    return true;
}
// Original 0x00415bd0.
HRESULT CD3DFramework7::Initialize(HWND hWnd,GUID* driver,GUID* device,
                                  DDSURFACEDESC2* mode,DWORD flags){
    if(!hWnd||!device||(!mode&&(flags&1u)))return static_cast<HRESULT>(0x80070057u);
    m_hWnd=hWnd;m_bIsStereo=FALSE;m_bIsFullscreen=(flags&1u)?TRUE:FALSE;
    if((flags&2u)&&(flags&1u)&&(mode->ddsCaps.dwCaps2&0x80000u))m_bIsStereo=TRUE;
    HRESULT hr=CreateEnvironment(driver,device,mode,flags);
    if(FAILED(hr)){DestroyObjects();return hr;}
    return S_OK;
}
// Original 0x00415960.
HRESULT CD3DFramework7::CreateEnvironment(GUID* driver,GUID* device,
                                         DDSURFACEDESC2* mode,DWORD flags){
    if(recovered_guid_equal(*device,recovered_guids::memory_4000_device_a)||
       recovered_guid_equal(*device,recovered_guids::memory_4000_device_b))m_dwDeviceMemType=0x4000;
    else m_dwDeviceMemType=0x800;
    HRESULT hr=CreateDirectDraw(driver,flags);if(FAILED(hr))return hr;
    if(flags&1u)hr=CreateFullscreenBuffers(mode);else hr=CreateWindowedBuffers();
    if(FAILED(hr))return hr;
    hr=CreateClipperForBackBuffer();if(FAILED(hr))return hr;
    hr=CreateDirect3D(device);if(FAILED(hr))return hr;
    if(flags&4u)hr=CreateZBuffer(device);
    if(FAILED(hr))return hr;
    return S_OK;
}
// Original 0x00415780.
HRESULT CD3DFramework7::CreateDirectDraw(GUID* driver,DWORD flags){
    if(FAILED(DirectDrawCreateEx(driver,reinterpret_cast<void**>(&m_pDD),
                               recovered_guids::directdraw7,nullptr)))
        return static_cast<HRESULT>(0x82000001u);
    DWORD level=m_bIsFullscreen?0x13u:8u;
    if(!(flags&8u))level|=0x800u;
    if(FAILED(m_pDD->SetCooperativeLevel(m_hWnd,level)))return static_cast<HRESULT>(0x82000002u);
    if(!m_bIsFullscreen){
        DDSURFACEDESC2 mode;mode.dwSize=124;
        m_pDD->GetDisplayMode(&mode);
        if(mode.ddpfPixelFormat.dwRGBBitCount<=8)return static_cast<HRESULT>(0x8200000eu);
    }
    return S_OK;
}
// Original 0x00415880.
HRESULT CD3DFramework7::CreateDirect3D(GUID* device){
    if(FAILED(m_pDD->QueryInterface(recovered_guids::direct3d7,reinterpret_cast<void**>(&m_pD3D))))
        return static_cast<HRESULT>(0x82000003u);
    if(FAILED(m_pD3D->CreateDevice(*device,m_pddsBackBuffer,&m_pd3dDevice)))
        return static_cast<HRESULT>(0x82000004u);
    D3DVIEWPORT7 view{0,0,m_dwRenderWidth,m_dwRenderHeight,0.0f,1.0f};
    if(FAILED(m_pd3dDevice->SetViewport(&view)))return static_cast<HRESULT>(0x82000007u);
    return S_OK;
}
// Original 0x00414f20. Prefer the back-buffer bit depth, then try 16 bits.
HRESULT CD3DFramework7::CreateZBuffer(GUID* device){
    D3DDEVICEDESC7 caps;
    m_pd3dDevice->GetCaps(&caps);
    if(caps.dpcTriCaps.dwRasterCaps&0x8000u)return S_OK;
    DDSURFACEDESC2 desc;desc.dwSize=124;
    m_pddsBackBuffer->GetSurfaceDesc(&desc);
    desc.dwFlags=0x1007;desc.ddsCaps.dwCaps=m_dwDeviceMemType|0x20000u;
    desc.ddpfPixelFormat.dwSize=0;
    m_pD3D->EnumZBufferFormats(*device,EnumZBufferFormatsCallback,&desc.ddpfPixelFormat);
    if(!desc.ddpfPixelFormat.dwSize){
        desc.ddpfPixelFormat.dwZBufferBitDepth=16;
        m_pD3D->EnumZBufferFormats(*device,EnumZBufferFormatsCallback,&desc.ddpfPixelFormat);
        if(!desc.ddpfPixelFormat.dwSize)return static_cast<HRESULT>(0x82000005u);
    }
    HRESULT hr=m_pDD->CreateSurface(&desc,&m_pddsZBuffer,nullptr);
    if(FAILED(hr))return static_cast<DWORD>(hr)==0x8876017cu?hr:static_cast<HRESULT>(0x82000005u);
    if(FAILED(m_pddsBackBuffer->AddAttachedSurface(m_pddsZBuffer)))return static_cast<HRESULT>(0x82000005u);
    if(m_bIsStereo&&FAILED(m_pddsBackBufferLeft->AddAttachedSurface(m_pddsZBuffer)))
        return static_cast<HRESULT>(0x82000005u);
    if(FAILED(m_pd3dDevice->SetRenderTarget(m_pddsBackBuffer,0)))return static_cast<HRESULT>(0x82000005u);
    return S_OK;
}
// Original 0x00415f30. Return 0 to stop enumeration on the first matching depth.
HRESULT CALLBACK EnumZBufferFormatsCallback(DDPIXELFORMAT* candidate,void* context){
    auto* desired=static_cast<DDPIXELFORMAT*>(context);
    if(desired->dwZBufferBitDepth==candidate->dwZBufferBitDepth){*desired=*candidate;return 0;}
    return 1;
}
