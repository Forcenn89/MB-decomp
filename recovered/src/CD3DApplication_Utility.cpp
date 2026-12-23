#include "recovered_services.hpp"

#include <cstdio>

namespace {
DWORD fpsFrameCount=0;          // original global at VA 0x004d0a18
float fpsLastUpdateSeconds=0.0f; // original global at VA 0x004d0a14
}

// Original 0x0040fc10 / 0x0040fc40.
LRESULT CD3DApplication::OnQuerySuspend(DWORD flags) {
    (void)flags;
    Pause(TRUE);
    return TRUE;
}

LRESULT CD3DApplication::OnResumeSuspend(DWORD data) {
    (void)data;
    Pause(FALSE);
    return TRUE;
}

// Original 0x00410fc0.
D3DVECTOR CrossProduct(const D3DVECTOR& left,const D3DVECTOR& right) {
    return MakeD3DVector(left.y*right.z-left.z*right.y,
                     left.z*right.x-left.x*right.z,
                     left.x*right.y-left.y*right.x);
}

// Original 0x0040fc70. The two eye matrices offset the camera along its
// normalized right vector; the center matrix keeps the requested eye point.
void CD3DApplication::SetViewParams(D3DVECTOR* eye,D3DVECTOR* lookAt,
                                    D3DVECTOR* up,float eyeDistance) {
    const D3DVECTOR direction=*lookAt-*eye;
    const D3DVECTOR right=CrossProduct(direction,*up);
    const D3DVECTOR eyeOffset=Normalize(right)*eyeDistance;
    D3DVECTOR leftEye=*eye+eyeOffset;
    D3DVECTOR rightEye=*eye-eyeOffset;
    D3DUtil_SetViewMatrix(m_matLeftView,leftEye,*lookAt,*up);
    D3DUtil_SetViewMatrix(m_matRightView,rightEye,*lookAt,*up);
    D3DUtil_SetViewMatrix(m_matView,*eye,*lookAt,*up);
}

// Original 0x0040fd80. The frame rate is refreshed once per elapsed second.
void CD3DApplication::UpdateStats() {
    const float nowSeconds=static_cast<float>(timeGetTime())*0.001f;
    ++fpsFrameCount;
    const float elapsed=nowSeconds-fpsLastUpdateSeconds;
    if(elapsed>1.0f) {
        m_fFPS=static_cast<float>(fpsFrameCount)/elapsed;
        fpsLastUpdateSeconds=nowSeconds;
        fpsFrameCount=0;
    }
    if(m_bShowStats) {
        char text[96];
        std::sprintf(text,"%7.02f fps (%dx%dx%d)",m_fFPS,
            static_cast<int>(m_ddsdRenderTarget.dwWidth),
            static_cast<int>(m_ddsdRenderTarget.dwHeight),
            static_cast<int>(m_ddsdRenderTarget.ddpfPixelFormat.dwRGBBitCount));
        OutputText(0,0,text);
    }
}

// Original 0x00410bf0. Text appears on the primary surface in white and, when
// stereo rendering is active, on the left surface in magenta.
void CD3DApplication::OutputText(DWORD x,DWORD y,char* text) {
    if(m_pddsRenderTarget) {
        HDC dc=nullptr;
        if(SUCCEEDED(m_pddsRenderTarget->GetDC(&dc))) {
            SetTextColor(dc,0xffff);
            SetBkMode(dc,TRANSPARENT);
            ExtTextOutA(dc,static_cast<int>(x),static_cast<int>(y),0,nullptr,
                        text,static_cast<UINT>(lstrlenA(text)),nullptr);
            m_pddsRenderTarget->ReleaseDC(dc);
        }
    }
    if(m_pddsRenderTargetLeft) {
        HDC dc=nullptr;
        if(SUCCEEDED(m_pddsRenderTargetLeft->GetDC(&dc))) {
            SetTextColor(dc,0xff00ff);
            SetBkMode(dc,TRANSPARENT);
            ExtTextOutA(dc,static_cast<int>(x),static_cast<int>(y),0,nullptr,
                        text,static_cast<UINT>(lstrlenA(text)),nullptr);
            m_pddsRenderTargetLeft->ReleaseDC(dc);
        }
    }
}

// Original 0x0040f870. The HRESULT values and message text follow the
// framework's local DirectDraw/Direct3D error table.
void CD3DApplication::DisplayFrameworkError(HRESULT hr, DWORD type) {
    const char* message = "Generic application error.\n\nEnable debug output for detailed information.";
    switch (static_cast<unsigned int>(hr)) {
    case 0x81000001u:
        message = "Could not create DirectDraw!";
        break;
    case 0x81000002u:
        message = "Enumeration failed. Your system may be in an\nunstable state and need to be rebooted";
        break;
    case 0x81000003u:
        message = "Could not find any compatible devices.\n\nTry enabling the reference rasterizer using\nEnableRefRast.reg.";
        break;
    case 0x81000004u:
        message = "Could not find any compatible Direct3D\ndevices.";
        break;
    case 0x82000000u:
        message = "Generic initialization error.\n\nEnable debug output for detailed information.";
        break;
    case 0x82000001u:
        message = "No DirectDraw";
        break;
    case 0x82000002u:
        message = "No Direct3D";
        break;
    case 0x82000003u:
        message = "This game requires a 16-bit (or higher) display mode\nto run in a window.\n\nPlease switch your desktop settings accordingly.";
        break;
    case 0x82000004u:
        message = "Could not set Cooperative Level";
        break;
    case 0x82000005u:
        message = "Could not create the Direct3DDevice object.";
        break;
    case 0x82000006u:
        message = "No ZBuffer";
        break;
    case 0x82000007u:
        message = "Invalid Z-buffer depth. Try switching modes\nfrom 16- to 32-bit (or vice versa)";
        break;
    case 0x82000008u:
        message = "No Viewport";
        break;
    case 0x82000009u:
        message = "No primary";
        break;
    case 0x8200000au:
        message = "No Clipper";
        break;
    case 0x8200000bu:
        message = "Bad display mode";
        break;
    case 0x8200000cu:
        message = "No backbuffer";
        break;
    case 0x8200000du:
        message = "A DDraw object has a non-zero reference\ncount (meaning it was not properly cleaned up).";
        break;
    case 0x8200000eu:
        message = "No render target";
        break;
    case 0x8007000eu:
        message = "Not enough memory!";
        break;
    case 0x8876017cu:
        message = "There was insufficient video memory to use the\nhardware device.";
        break;
    default:
        break;
    }

    char messageBuffer[512];
    lstrcpynA(messageBuffer, message, static_cast<int>(sizeof(messageBuffer)));
    UINT icon = 0x30;
    if (type == 1) {
        lstrcatA(messageBuffer, "\n\nThis game will now exit.");
        icon = 0x10;
    } else if (type == 2) {
        lstrcatA(messageBuffer, "\n\nSwitching to software rasterizer.");
    }
    MessageBoxA(nullptr, messageBuffer, m_strWindowTitle, icon);
}

// Original 0x00410e50.
D3DVECTOR operator*(const D3DVECTOR& vector,float scale) {
    return MakeD3DVector(vector.x*scale,vector.y*scale,vector.z*scale);
}

// These default hooks are no-op S_OK implementations in the original base.
// Original VAs: 0x00411120, 0x00411130, 0x00411140, 0x004111f0,
// 0x00411260 and 0x00411270.
HRESULT CD3DApplication::DeleteDeviceObjects() { return S_OK; }
HRESULT CD3DApplication::FinalCleanup() { return S_OK; }
HRESULT CD3DApplication::FrameMove(DWORD) { return S_OK; }
HRESULT CD3DApplication::InitDeviceObjects() { return S_OK; }
HRESULT CD3DApplication::OneTimeSceneInit() { return S_OK; }
HRESULT CD3DApplication::Render() { return S_OK; }
