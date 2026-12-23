#include "recovered_services.hpp"

namespace {

constexpr HRESULT kDdErrSurfaceBusy = static_cast<HRESULT>(0x8876021cu);
constexpr HRESULT kInvalidArgument = static_cast<HRESULT>(0x80070057u);
constexpr HRESULT kFailure = static_cast<HRESULT>(0x80004005u);
constexpr DWORD kD3DTextureCapsPowerOfTwo = 0x00000002u;
constexpr DWORD kD3DTextureCapsSquareOnly = 0x00000020u;
constexpr DWORD kSurfaceCapsTexture = 0x00001000u;
constexpr DWORD kSurfaceCapsSystemMemory = 0x00000800u;
constexpr DWORD kSurfaceCapsManaged = 0x00000010u;
constexpr DWORD kBltWait = 0x01000000u;
constexpr DWORD kRopSrcCopy = 0x00cc0020u;
constexpr DWORD kPaletteBaseFlags = 0x44u;
constexpr DWORD kPaletteAlphaFlag = 0x400u;

struct TextureSearchContext {
    DWORD requestedBits;
    DWORD requireAlpha;
    DWORD acceptFirstRgb;
    DWORD found;
    DDPIXELFORMAT pixelFormat;
};

struct PaletteEntry {
    BYTE red;
    BYTE green;
    BYTE blue;
    BYTE flags;
};

template<class Result, class Interface, class... Args>
Result CallCom(Interface* object, unsigned slot, Args... args) {
    void** vtable = *reinterpret_cast<void***>(object);
    using Method = Result (WINAPI *)(Interface*, Args...);
    return reinterpret_cast<Method>(vtable[slot])(object, args...);
}

void CopyPixelFormat(DDPIXELFORMAT& destination,
                     const DDPIXELFORMAT& source) {
    BYTE* out = reinterpret_cast<BYTE*>(&destination);
    const BYTE* in = reinterpret_cast<const BYTE*>(&source);
    for (DWORD i = 0; i < sizeof(DDPIXELFORMAT); ++i) out[i] = in[i];
}

DWORD PixelMask(const DDPIXELFORMAT& format, unsigned index) {
    const DWORD* words = reinterpret_cast<const DWORD*>(&format);
    return words[4u + index];
}

DWORD RoundUpToPowerOfTwo(DWORD value) {
    DWORD rounded = 1;
    while (value > rounded) rounded <<= 1;
    return rounded;
}

bool EqualGuid(const GUID& left, const GUID& right) {
    const BYTE* a = reinterpret_cast<const BYTE*>(&left);
    const BYTE* b = reinterpret_cast<const BYTE*>(&right);
    for (DWORD i = 0; i < sizeof(GUID); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

bool UsesManagedTextureCaps(const GUID& deviceGuid) {
    // GUID bytes are recorded in analysis/framework_guids.json at 0x4b8358
    // and 0x4b8318 in the matching executable.
    static const GUID memoryDeviceA = {
        0x84e63de0u, 0x46aau, 0x11cfu,
        {0x81, 0x6f, 0x00, 0x00, 0xc0, 0x20, 0x15, 0x6e}
    };
    static const GUID memoryDeviceB = {
        0xf5049e78u, 0x4861u, 0x11d2u,
        {0xa4, 0x07, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8}
    };
    return EqualGuid(deviceGuid, memoryDeviceA) ||
           EqualGuid(deviceGuid, memoryDeviceB);
}

struct ChannelTransform {
    DWORD mask;
    DWORD sourceRightShift;
    DWORD destinationLeftShift;
};

ChannelTransform MakeChannelTransform(DWORD mask) {
    DWORD bits = mask;
    DWORD destinationShift = 0;
    DWORD sourceShift = 8;

    while (bits != 0) {
        bits >>= 1;
        if (bits == 0 || (bits & 1u) != 0) break;
        ++destinationShift;
    }
    while (bits != 0) {
        bits >>= 1;
        if (bits != 0) --sourceShift;
    }
    return {mask, sourceShift, destinationShift};
}

DWORD PackChannel(BYTE component, const ChannelTransform& transform) {
    return ((static_cast<DWORD>(component) >> transform.sourceRightShift)
            << transform.destinationLeftShift) & transform.mask;
}

} // namespace

HRESULT CALLBACK TextureSearchCallback(DDPIXELFORMAT* candidate,
                                       void* opaqueContext) {
    if (candidate == nullptr || opaqueContext == nullptr) return 1;

    TextureSearchContext* context =
        static_cast<TextureSearchContext*>(opaqueContext);
    if ((candidate->dwFlags & 0x000e0000u) != 0) return 1;

    if (context->acceptFirstRgb != 0) {
        if ((candidate->dwFlags & 0x00000020u) == 0) return 1;
    } else {
        if (candidate->dwRGBBitCount < 16 || candidate->dwFourCC == 0x0000f000u)
            return 1;
        const DWORD hasAlpha = candidate->dwFlags & 1u;
        if ((hasAlpha != 0) != (context->requireAlpha != 0)) return 1;
        if (candidate->dwRGBBitCount != context->requestedBits) return 1;
    }

    CopyPixelFormat(context->pixelFormat, *candidate);
    context->found = 1;
    return 0;
}

HRESULT TextureContainer::Restore(IDirect3DDevice7* pd3dDevice) {
    if (m_pddsSurface != nullptr) {
        m_pddsSurface->Release();
        m_pddsSurface = nullptr;
    }
    if (pd3dDevice == nullptr) return kInvalidArgument;

    D3DDEVICEDESC7 deviceDescription{};
    if (FAILED(pd3dDevice->GetCaps(&deviceDescription))) return kFailure;

    DDSURFACEDESC2 surfaceDescription{};
    D3DUtil_InitSurfaceDesc(surfaceDescription, 0, 0);
    surfaceDescription.dwFlags = 0x00101007u;
    surfaceDescription.dwTextureStage = m_dwStage;
    surfaceDescription.ddsCaps.dwCaps = kSurfaceCapsTexture;
    surfaceDescription.dwWidth = m_dwWidth;
    surfaceDescription.dwHeight = m_dwHeight;

    const DWORD textureCaps = deviceDescription.dpcTriCaps.dwTextureCaps;
    if ((textureCaps & kD3DTextureCapsPowerOfTwo) != 0) {
        surfaceDescription.dwWidth =
            RoundUpToPowerOfTwo(surfaceDescription.dwWidth);
        surfaceDescription.dwHeight =
            RoundUpToPowerOfTwo(surfaceDescription.dwHeight);
    }
    const DWORD maximumWidth = deviceDescription.dwMaxTextureWidth != 0
        ? deviceDescription.dwMaxTextureWidth : 0x100u;
    const DWORD maximumHeight = deviceDescription.dwMaxTextureHeight != 0
        ? deviceDescription.dwMaxTextureHeight : 0x100u;
    if (surfaceDescription.dwWidth >= maximumWidth)
        surfaceDescription.dwWidth = maximumWidth;
    if (surfaceDescription.dwHeight >= maximumHeight)
        surfaceDescription.dwHeight = maximumHeight;
    if ((textureCaps & kD3DTextureCapsSquareOnly) != 0) {
        if (surfaceDescription.dwWidth > surfaceDescription.dwHeight)
            surfaceDescription.dwHeight = surfaceDescription.dwWidth;
        else
            surfaceDescription.dwWidth = surfaceDescription.dwHeight;
    }

    DWORD desiredBits = m_dwBPP;
    if ((m_dwFlags & 8u) != 0)
        desiredBits = 16;
    else if ((m_dwFlags & 4u) != 0)
        desiredBits = 32;

    TextureSearchContext search{};
    search.requestedBits = desiredBits;
    search.requireAlpha = static_cast<DWORD>(m_bHasAlpha != 0);
    search.acceptFirstRgb = static_cast<DWORD>(m_dwBPP <= 8);

    if ((m_dwFlags & 3u) != 0 && m_dwBPP <= 8) {
        search.requireAlpha = 1;
        search.acceptFirstRgb =
            static_cast<DWORD>((m_dwFlags & 0x80u) != 0);
    }

    using EnumTextureFormatsCallback = HRESULT (CALLBACK *)(DDPIXELFORMAT*, void*);
    CallCom<HRESULT>(pd3dDevice, 4,
                     static_cast<EnumTextureFormatsCallback>(TextureSearchCallback),
                     &search);
    if (search.found == 0) {
        search.acceptFirstRgb = 0;
        search.requestedBits = 16;
        search.found = 0;
        CallCom<HRESULT>(pd3dDevice, 4,
                         static_cast<EnumTextureFormatsCallback>(TextureSearchCallback),
                         &search);
        if (search.found == 0) return kFailure;
    }
    CopyPixelFormat(surfaceDescription.ddpfPixelFormat, search.pixelFormat);

    IDirectDrawSurface7* renderTarget = nullptr;
    CallCom<HRESULT>(pd3dDevice, 9, &renderTarget);
    IDirectDraw7* directDraw = nullptr;
    CallCom<HRESULT>(renderTarget, 36, &directDraw);
    renderTarget->Release();

    if (UsesManagedTextureCaps(deviceDescription.deviceGUID)) {
        surfaceDescription.ddsCaps.dwCaps2 = kSurfaceCapsManaged;
    } else {
        surfaceDescription.ddsCaps.dwCaps |= kSurfaceCapsSystemMemory;
    }

    const HRESULT createResult =
        directDraw->CreateSurface(&surfaceDescription, &m_pddsSurface, nullptr);
    directDraw->Release();
    if (FAILED(createResult)) return createResult;

    if (m_hbmBitmap != nullptr) return CopyBitmapToSurface();
    if (m_pRGBAData != nullptr) return CopyRGBADataToSurface();
    return S_OK;
}

HRESULT TextureContainer::CopyBitmapToSurface() {
    IDirectDraw7* directDraw = nullptr;
    CallCom<HRESULT>(m_pddsSurface, 36, &directDraw);

    BITMAP bitmap{};
    GetObjectA(m_hbmBitmap, 0x18, &bitmap);

    DDSURFACEDESC2 description{};
    description.dwSize = 0x7c;
    m_pddsSurface->GetSurfaceDesc(&description);
    description.dwSize = 0x7c;
    description.dwFlags = 0x00101007u;
    description.ddsCaps.dwCaps = 0x1800u;
    description.ddsCaps.dwCaps2 = 0;
    description.dwWidth = static_cast<DWORD>(bitmap.bmWidth);
    description.dwHeight = static_cast<DWORD>(bitmap.bmHeight);

    IDirectDrawSurface7* systemSurface = nullptr;
    const HRESULT createResult =
        directDraw->CreateSurface(&description, &systemSurface, nullptr);
    if (FAILED(createResult)) {
        directDraw->Release();
        return createResult;
    }

    HDC bitmapDC = CreateCompatibleDC(nullptr);
    if (bitmapDC == nullptr) {
        systemSurface->Release();
        directDraw->Release();
        return createResult;
    }
    SelectObject(bitmapDC, m_hbmBitmap);

    if (description.ddpfPixelFormat.dwRGBBitCount == 8) {
        RGBQUAD colorTable[256]{};
        const UINT colorCount = GetDIBColorTable(bitmapDC, 0, 256, colorTable);
        PaletteEntry paletteEntries[256]{};
        for (UINT i = 0; i < colorCount; ++i) {
            const DWORD color =
                (static_cast<DWORD>(colorTable[i].rgbRed) << 16) |
                (static_cast<DWORD>(colorTable[i].rgbGreen) << 8) |
                static_cast<DWORD>(colorTable[i].rgbBlue);
            paletteEntries[i].red = colorTable[i].rgbRed;
            paletteEntries[i].green = colorTable[i].rgbGreen;
            paletteEntries[i].blue = colorTable[i].rgbBlue;
            paletteEntries[i].flags = 0;

            if ((m_dwFlags & 2u) != 0) {
                if (color != 0) paletteEntries[i].flags = 0xff;
            } else if ((m_dwFlags & 1u) != 0 && color != 0x00ffffffu) {
                paletteEntries[i].flags = 0xff;
            }
        }

        DWORD paletteFlags = kPaletteBaseFlags;
        if ((m_dwFlags & 3u) != 0) paletteFlags |= kPaletteAlphaFlag;
        void* palette = nullptr;
        CallCom<HRESULT>(directDraw, 5, paletteFlags, paletteEntries,
                         &palette, static_cast<void*>(nullptr));
        if (palette != nullptr) {
            CallCom<HRESULT>(systemSurface, 31, palette);
            CallCom<HRESULT>(m_pddsSurface, 31, palette);
            CallCom<DWORD>(palette, 2);
        }
    }

    HDC surfaceDC = nullptr;
    if (CallCom<HRESULT>(systemSurface, 17, &surfaceDC) >= 0) {
        BitBlt(surfaceDC, 0, 0, bitmap.bmWidth, bitmap.bmHeight,
               bitmapDC, 0, 0, kRopSrcCopy);
        CallCom<HRESULT>(systemSurface, 26, surfaceDC);
    }
    DeleteDC(bitmapDC);

    CallCom<HRESULT>(m_pddsSurface, 5, static_cast<RECT*>(nullptr),
                     systemSurface, static_cast<RECT*>(nullptr), kBltWait,
                     static_cast<void*>(nullptr));
    systemSurface->Release();
    directDraw->Release();
    return S_OK;
}

HRESULT TextureContainer::CopyRGBADataToSurface() {
    IDirectDraw7* directDraw = nullptr;
    CallCom<HRESULT>(m_pddsSurface, 36, &directDraw);

    DDSURFACEDESC2 description{};
    description.dwSize = 0x7c;
    m_pddsSurface->GetSurfaceDesc(&description);
    description.dwFlags = 0x00101007u;
    description.ddsCaps.dwCaps = 0x1800u;
    description.ddsCaps.dwCaps2 = 0;
    description.dwWidth = m_dwWidth;
    description.dwHeight = m_dwHeight;

    IDirectDrawSurface7* systemSurface = nullptr;
    const HRESULT createResult =
        directDraw->CreateSurface(&description, &systemSurface, nullptr);
    if (FAILED(createResult)) {
        directDraw->Release();
        return S_OK;
    }

    HRESULT lockResult;
    do {
        lockResult = CallCom<HRESULT>(systemSurface, 25,
                                      static_cast<RECT*>(nullptr),
                                      &description, 0u,
                                      static_cast<HANDLE>(nullptr));
    } while (lockResult == kDdErrSurfaceBusy);

    if (FAILED(lockResult)) {
        systemSurface->Release();
        directDraw->Release();
        return S_OK;
    }

    const DWORD bitsPerPixel = description.ddpfPixelFormat.dwRGBBitCount;
    const DWORD redMask = PixelMask(description.ddpfPixelFormat, 0);
    const DWORD greenMask = PixelMask(description.ddpfPixelFormat, 1);
    const DWORD blueMask = PixelMask(description.ddpfPixelFormat, 2);
    const DWORD alphaMask = PixelMask(description.ddpfPixelFormat, 3);
    const ChannelTransform alphaTransform = MakeChannelTransform(alphaMask);
    const ChannelTransform redTransform = MakeChannelTransform(redMask);
    const ChannelTransform greenTransform = MakeChannelTransform(greenMask);
    const ChannelTransform blueTransform = MakeChannelTransform(blueMask);

    for (DWORD y = 0; y < m_dwHeight; ++y) {
        const LONG rowOffset = static_cast<LONG>(y) * description.lPitch;
        BYTE* destination = static_cast<BYTE*>(description.lpSurface) + rowOffset;
        for (DWORD x = 0; x < m_dwWidth; ++x) {
            const DWORD rgba = m_pRGBAData[y * m_dwWidth + x];
            const BYTE alpha = static_cast<BYTE>((rgba >> 24) & 0xffu);
            const BYTE red = static_cast<BYTE>((rgba >> 16) & 0xffu);
            const BYTE green = static_cast<BYTE>((rgba >> 8) & 0xffu);
            const BYTE blue = static_cast<BYTE>(rgba & 0xffu);
            DWORD packed = PackChannel(alpha, alphaTransform);
            packed += PackChannel(red, redTransform);
            packed += PackChannel(green, greenTransform);
            packed += PackChannel(blue, blueTransform);

            if (bitsPerPixel == 32) {
                *reinterpret_cast<DWORD*>(destination + x * 4u) = packed;
            } else if (bitsPerPixel == 16) {
                *reinterpret_cast<WORD*>(destination + x * 2u) =
                    static_cast<WORD>(packed);
            }
        }
    }

    if ((m_dwFlags & 3u) != 0) {
        const DWORD rgbMask = redMask | greenMask | blueMask;
        const DWORD transparentPixel = (m_dwFlags & 1u) != 0 ? rgbMask : 0;
        for (DWORD y = 0; y < m_dwHeight; ++y) {
            const LONG rowOffset = static_cast<LONG>(y) * description.lPitch;
            BYTE* destination = static_cast<BYTE*>(description.lpSurface) + rowOffset;
            for (DWORD x = 0; x < m_dwWidth; ++x) {
                if (bitsPerPixel == 16) {
                    WORD& pixel = *reinterpret_cast<WORD*>(destination + x * 2u);
                    pixel = static_cast<WORD>(pixel & rgbMask);
                    if (pixel != transparentPixel)
                        pixel = static_cast<WORD>(pixel | alphaMask);
                } else if (bitsPerPixel == 32) {
                    DWORD& pixel = *reinterpret_cast<DWORD*>(destination + x * 4u);
                    pixel &= rgbMask;
                    if (pixel != transparentPixel) pixel |= alphaMask;
                }
            }
        }
    }

    CallCom<HRESULT>(systemSurface, 32, static_cast<RECT*>(nullptr));
    CallCom<HRESULT>(m_pddsSurface, 5, static_cast<RECT*>(nullptr),
                     systemSurface, static_cast<RECT*>(nullptr), kBltWait,
                     static_cast<void*>(nullptr));
    systemSurface->Release();
    directDraw->Release();
    return S_OK;
}
