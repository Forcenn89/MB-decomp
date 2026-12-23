#include "recovered_application.hpp"

IDirect3DDevice7* CD3DApplication::GetD3DDevice() const { return m_pd3dDevice; }
IDirectDraw7* CD3DApplication::GetDDraw() const { return m_pDD; }
IDirectDrawSurface7* CD3DApplication::GetBackBuffer() const { return m_pddsRenderTarget; }
int CD3DApplication::GetFPS() const { return static_cast<int>(m_fFPS + 0.5f); }
HWND CD3DApplication::GetHWND() const { return m_hWnd; }
int CD3DApplication::GetScreenWidth() const {
    return static_cast<int>(m_pFramework->GetRenderWidth());
}
int CD3DApplication::GetScreenHeight() const {
    return static_cast<int>(m_pFramework->GetRenderHeight());
}
