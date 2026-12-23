#include "recovered_services.hpp"
CD3DApplication* recovered_application_instance;

// Original 0x0040feb0, 329 bytes. Unassigned timing/descriptor/matrix bytes
// remain uninitialized as in the original; do not replace this with memset.
CD3DApplication::CD3DApplication() {
    m_pFramework=nullptr; m_hWnd=nullptr;
    m_pDD=nullptr; m_pD3D=nullptr; m_pd3dDevice=nullptr;
    m_pddsRenderTarget=nullptr; m_pddsRenderTargetLeft=nullptr;
    m_bActive=FALSE; m_bReady=FALSE; m_bFrameMoving=TRUE; m_bSingleStep=FALSE;
    m_fFPS=0.0f;
    m_strWinClassName=const_cast<char*>("D3D Window Class");
    m_strWindowTitle=const_cast<char*>("D3D Application");
    m_bAppUseZBuffer=FALSE; m_bShowStats=FALSE; m_bUseAccelKeys=FALSE;
    m_bStartHEL=FALSE; m_bStartFullScreen=FALSE;
    m_wScreenWidth=640; m_wScreenHeight=480; m_fnConfirmDevice=nullptr;
    recovered_application_instance=this;
}

// Original 0x0040f340, 401 bytes. Keep hardware->software fallback ordering.
HRESULT CD3DApplication::Initialize3DEnvironment() {
    DWORD flags=0;
    flags |= m_pDeviceInfo->bWindowed ? 0u : 1u;
    flags |= m_bAppUseZBuffer ? 4u : 0u;
    HRESULT hr=m_pFramework->Initialize(m_hWnd, m_pDeviceInfo->pDriverGUID,
        m_pDeviceInfo->pDeviceGUID, &m_pDeviceInfo->ddsdFullscreenMode, flags);
    if (SUCCEEDED(hr)) {
        m_pDD=m_pFramework->GetDirectDraw();
        m_pD3D=m_pFramework->GetDirect3D();
        m_pd3dDevice=m_pFramework->GetD3DDevice();
        m_pddsRenderTarget=m_pFramework->GetRenderSurface();
        m_pddsRenderTargetLeft=m_pFramework->GetRenderSurfaceLeft();
        m_ddsdRenderTarget.dwSize=124;
        m_pddsRenderTarget->GetSurfaceDesc(&m_ddsdRenderTarget);
        hr=InitDeviceObjects();
        if (SUCCEEDED(hr)) return S_OK;
        DeleteDeviceObjects();
        m_pFramework->DestroyObjects();
    }
    if (m_pDeviceInfo->bHardware) {
        DisplayFrameworkError(hr,2);
        D3DEnum_SelectDefaultDevice(&m_pDeviceInfo,3);
        return Initialize3DEnvironment();
    }
    return hr;
}
