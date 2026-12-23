#include "recovered_application.hpp"
#include "startup_diagnostics.hpp"

// Original 0x0040f670, size 366. HRESULT values retained numerically to avoid
// inferring symbolic SDK names from memory. No new error-handling is added.
HRESULT CD3DApplication::Render3DEnvironment()
{
    DWORD tick = timeGetTime();
    if (tick < m_dwLastFrameTime)
        m_dwLastFrameTime = tick;
    DWORD elapsed = tick - m_dwLastFrameTime;
    if (elapsed < 10)
        return S_OK;
    DWORD frameCount = elapsed / 10;
    m_dwLastFrameTime = tick - elapsed % 10;

    HRESULT hr = m_pDD->TestCooperativeLevel();
    if (FAILED(hr)) {
        switch (static_cast<DWORD>(hr)) {
        case 0x887600e1u:
        case 0x88760245u:
            return S_OK;
        case 0x8876024bu:
            if (m_pDeviceInfo->bWindowed)
                return Change3DEnvironment();
            break;
        }
        return hr;
    }
    if (m_bFrameMoving || m_bSingleStep) {
        hr = FrameMove(frameCount);
        if (FAILED(hr))
            return hr;
        m_bSingleStep = FALSE;
    }
    hr = Render();
    if (FAILED(hr))
        return hr;
    UpdateStats();
    hr = m_pFramework->ShowFrame();
    if (SUCCEEDED(hr)) {
        static bool firstFrameLogged = false;
        if (!firstFrameLogged) {
            startup_diagnostics::Mark("frame.first.presented");
            firstFrameLogged = true;
        }
    }
    if (FAILED(hr)) {
        if (static_cast<DWORD>(hr) != 0x887601c2u)
            return hr;
        m_pFramework->RestoreSurfaces();
        RestoreSurfaces();
    }
    return S_OK;
}
