#include "recovered_services.hpp"

void D3DUtil_InitSurfaceDesc(DDSURFACEDESC2& description, DWORD flags, DWORD caps) {
    BYTE* bytes = reinterpret_cast<BYTE*>(&description);
    for (DWORD i = 0; i < 0x7c; ++i) bytes[i] = 0;
    description.dwSize = 0x7c;
    description.dwFlags = flags;
    description.ddpfPixelFormat.dwSize = 0x20;
    description.ddsCaps.dwCaps = caps;
}

HRESULT CD3DApplication::RestoreSurfaces() {
    return S_OK;
}
