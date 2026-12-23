#include "recovered_application.hpp"

// Original 0x004278d0, size 160. COM slots verified against Direct3D7 types:
// Clear +0x28, BeginScene +0x14, EndScene +0x18.
HRESULT XApplication::Render()
{
    m_pd3dDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
                       backgroundColor, 1.0f, 0);
    if (state == IN_PROCESS && SUCCEEDED(m_pd3dDevice->BeginScene())) {
        processObj->Render();
        fpsDisplay->Render();
        m_pd3dDevice->EndScene();
    }
    return S_OK;
}
