#include "recovered_services.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace {
enum : unsigned {
    kSurfaceGetDC = 17,
    kSurfaceGetSurfaceDesc = 22,
    kSurfaceLock = 25,
    kSurfaceReleaseDC = 26,
    kSurfaceRestore = 27,
    kSurfaceSetColorKey = 29,
    kSurfaceUnlock = 32
};

constexpr HRESULT kDDErrSurfaceLost = static_cast<HRESULT>(0x8876021cu);
constexpr DWORD kSRCCOPY = 0x00cc0020u;
constexpr DWORD kDDCKEY_SRCBLT = 0x00000008u;

template<class Result, class... Args>
Result CallSurface(void* object, unsigned slot, Args... args) {
    void** vtable = *reinterpret_cast<void***>(object);
    using Method = Result (WINAPI *)(void*, Args...);
    return reinterpret_cast<Method>(vtable[slot])(object, args...);
}

struct DirectDrawColorKey {
    DWORD low;
    DWORD high;
};

static_assert(sizeof(DirectDrawColorKey) == 8, "DirectDraw color key size");
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(BITMAP) == 24, "Win32 BITMAP size");
static_assert(sizeof(DDSURFACEDESC2) == 0x7c, "DirectDraw surface descriptor size");
#endif

} // namespace

IDirectDrawSurface7* DDLoadBitmap(IDirectDraw7* draw, const char* bitmapName,
                                  int& bitmapWidth, int& bitmapHeight) {
    bitmapWidth = -1;
    bitmapHeight = -1;

    HBITMAP bitmap = static_cast<HBITMAP>(LoadImageA(
        GetModuleHandleA(nullptr), bitmapName, 0, 0, 0, 0x2000));
    if (bitmap == nullptr) {
        bitmap = static_cast<HBITMAP>(LoadImageA(nullptr, bitmapName, 0, 0, 0, 0x2010));
    }
    if (bitmap == nullptr) return nullptr;

    BITMAP bitmapInfo;
    GetObjectA(bitmap, sizeof(bitmapInfo), &bitmapInfo);

    DDSURFACEDESC2 description;
    D3DUtil_InitSurfaceDesc(description, 7, 0x40);
    description.dwWidth = static_cast<DWORD>(bitmapInfo.bmWidth);
    description.dwHeight = static_cast<DWORD>(bitmapInfo.bmHeight);

    IDirectDrawSurface7* surface = nullptr;
    const HRESULT result = draw->CreateSurface(&description, &surface, nullptr);
    if (result != 0) return nullptr;

    DDCopyBitmap(surface, bitmap, 0, 0, 0, 0);
    DeleteObject(bitmap);
    bitmapWidth = bitmapInfo.bmWidth;
    bitmapHeight = bitmapInfo.bmHeight;
    return surface;
}

HRESULT DDReLoadBitmap(IDirectDrawSurface7* surface, const char* bitmapName) {
    HBITMAP bitmap = static_cast<HBITMAP>(LoadImageA(
        GetModuleHandleA(nullptr), bitmapName, 0, 0, 0, 0x2000));
    if (bitmap == nullptr)
        bitmap = static_cast<HBITMAP>(LoadImageA(nullptr, bitmapName, 0, 0, 0, 0x2010));
    if (bitmap == nullptr) {
        OutputDebugStringA("DDReLoadBitmap: bitmap load failed\n");
        return static_cast<HRESULT>(0x80004005u);
    }

    const HRESULT result = DDCopyBitmap(surface, bitmap, 0, 0, 0, 0);
    if (result != 0) OutputDebugStringA("DDReLoadBitmap: copy failed\n");
    DeleteObject(bitmap);
    return result;
}

HRESULT DDCopyBitmap(IDirectDrawSurface7* surface, HBITMAP bitmap,
                     int x, int y, int width, int height) {
    if (bitmap == nullptr || surface == nullptr) return static_cast<HRESULT>(0x80004005u);

    CallSurface<HRESULT>(surface, kSurfaceRestore);
    HDC sourceDC = CreateCompatibleDC(nullptr);
    if (sourceDC == nullptr) OutputDebugStringA("createcompatible dc failed\n");
    SelectObject(sourceDC, bitmap);

    BITMAP bitmapInfo;
    GetObjectA(bitmap, sizeof(bitmapInfo), &bitmapInfo);
    if (width == 0) width = bitmapInfo.bmWidth;
    if (height == 0) height = bitmapInfo.bmHeight;

    DDSURFACEDESC2 description;
    description.dwSize = sizeof(description);
    description.dwFlags = 6;
    HRESULT result = CallSurface<HRESULT>(surface, kSurfaceGetSurfaceDesc, &description);
    if (result == 0) {
        HDC destinationDC = nullptr;
        result = CallSurface<HRESULT>(surface, kSurfaceGetDC, &destinationDC);
        if (result == 0) {
            StretchBlt(destinationDC, x, y, width, height, sourceDC, 0, 0,
                       bitmapInfo.bmWidth, bitmapInfo.bmHeight, kSRCCOPY);
            CallSurface<HRESULT>(surface, kSurfaceReleaseDC, destinationDC);
        }
    }
    DeleteDC(sourceDC);
    return result;
}

DWORD DDColorMatch(IDirectDrawSurface7* surface, DWORD rgb) {
    DWORD matchedColor = 0xffffffffu;
    COLORREF originalPixel = 0xffffffffu;

    if (rgb != 0xffffffffu) {
        HDC dc = nullptr;
        if (CallSurface<HRESULT>(surface, kSurfaceGetDC, &dc) == 0) {
            originalPixel = GetPixel(dc, 0, 0);
            SetPixel(dc, 0, 0, rgb);
            CallSurface<HRESULT>(surface, kSurfaceReleaseDC, dc);
        }
    }

    DDSURFACEDESC2 description;
    description.dwSize = sizeof(description);
    HRESULT result;
    do {
        result = CallSurface<HRESULT>(surface, kSurfaceLock, static_cast<RECT*>(nullptr),
                                      &description, DWORD{0}, static_cast<HANDLE>(nullptr));
    } while (result == kDDErrSurfaceLost);

    if (result == 0) {
        matchedColor = *static_cast<DWORD*>(description.lpSurface);
        const DWORD bitsPerPixel = description.ddpfPixelFormat.dwRGBBitCount;
        if (bitsPerPixel < 32) matchedColor &= (DWORD{1} << bitsPerPixel) - 1;
        CallSurface<HRESULT>(surface, kSurfaceUnlock, static_cast<RECT*>(nullptr));
    }

    if (rgb != 0xffffffffu) {
        HDC dc = nullptr;
        if (CallSurface<HRESULT>(surface, kSurfaceGetDC, &dc) == 0) {
            SetPixel(dc, 0, 0, originalPixel);
            CallSurface<HRESULT>(surface, kSurfaceReleaseDC, dc);
        }
    }
    return matchedColor;
}

HRESULT DDSetColorKey(IDirectDrawSurface7* surface, DWORD rgb) {
    const DWORD color = DDColorMatch(surface, rgb);
    const DirectDrawColorKey key{color, color};
    return CallSurface<HRESULT>(surface, kSurfaceSetColorKey, kDDCKEY_SRCBLT, &key);
}

namespace {
struct BitmapInfoHeaderRaw {
    DWORD size;
    LONG width;
    LONG height;
    WORD planes;
    WORD bitCount;
    DWORD compression;
    DWORD imageSize;
    LONG xPixelsPerMeter;
    LONG yPixelsPerMeter;
    DWORD colorsUsed;
    DWORD colorsImportant;
};

#pragma pack(push, 1)
struct BitmapFileHeaderPacked {
    WORD type;
    DWORD size;
    WORD reserved1;
    WORD reserved2;
    DWORD pixelOffset;
};
#pragma pack(pop)

static_assert(sizeof(BitmapInfoHeaderRaw) == 40, "BMP info header size");
static_assert(sizeof(BitmapFileHeaderPacked) == 14, "BMP file header size");

void FillDefaultPalette(PALETTEENTRY* entries) {
    for (unsigned int i = 0; i < 256; ++i) {
        entries[i].peRed = static_cast<BYTE>(((i >> 5) & 7u) * 255u / 7u);
        entries[i].peGreen = static_cast<BYTE>(((i >> 2) & 7u) * 255u / 7u);
        entries[i].peBlue = static_cast<BYTE>((i & 3u) * 255u / 3u);
        entries[i].peFlags = 0;
    }
}

bool CopyBitmapPalette(const BYTE* bytes, PALETTEENTRY* entries,
                       unsigned int& entryCount) {
    if (bytes == nullptr) return false;
    BitmapInfoHeaderRaw info{};
    std::memcpy(&info, bytes, sizeof(info));
    if (info.size < sizeof(BitmapInfoHeaderRaw) || info.bitCount > 8) return false;
    unsigned int count = info.colorsUsed != 0
        ? info.colorsUsed : (1u << info.bitCount);
    count = std::min(count, 256u);
    const BYTE* colors = bytes + info.size;
    for (unsigned int i = 0; i < count; ++i) {
        entries[i].peRed = colors[i * 4u + 2u];
        entries[i].peGreen = colors[i * 4u + 1u];
        entries[i].peBlue = colors[i * 4u];
        entries[i].peFlags = 0;
    }
    entryCount = count;
    return true;
}
} // namespace

IDirectDrawPalette* DDLoadPalette(IDirectDraw7* draw, const char* bitmapName) {
    std::array<PALETTEENTRY, 256> entries{};
    FillDefaultPalette(entries.data());
    unsigned int entryCount = 256;

    if (bitmapName != nullptr) {
        HRSRC resource = FindResourceA(GetModuleHandleA(nullptr), bitmapName,
                                       MAKEINTRESOURCEA(2));
        if (resource != nullptr) {
            HGLOBAL loaded = LoadResource(GetModuleHandleA(nullptr), resource);
            const BYTE* data = static_cast<const BYTE*>(LockResource(loaded));
            if (data != nullptr) {
                const auto* header = reinterpret_cast<const BitmapInfoHeaderRaw*>(data);
                if (header->size >= sizeof(BitmapInfoHeaderRaw) && header->bitCount <= 8) {
                    entryCount = header->colorsUsed != 0
                        ? static_cast<unsigned int>(
                              std::min<DWORD>(header->colorsUsed, 256u))
                        : (1u << header->bitCount);
                    CopyBitmapPalette(data, entries.data(), entryCount);
                }
            }
        } else {
            FILE* file = std::fopen(bitmapName, "rb");
            if (file != nullptr) {
                BitmapFileHeaderPacked fileHeader{};
                BitmapInfoHeaderRaw info{};
                if (std::fread(&fileHeader, 1, sizeof(fileHeader), file) == sizeof(fileHeader) &&
                    std::fread(&info, 1, sizeof(info), file) == sizeof(info) &&
                    info.size >= sizeof(info) && info.bitCount <= 8) {
                    unsigned int count = info.colorsUsed != 0
                        ? info.colorsUsed : (1u << info.bitCount);
                    count = std::min(count, 256u);
                    if (info.size > sizeof(info))
                        std::fseek(file, static_cast<long>(info.size - sizeof(info)), SEEK_CUR);
                    std::array<BYTE, 1024> colors{};
                    const std::size_t got = std::fread(colors.data(), 4, count, file);
                    if (got == count) {
                        for (unsigned int i = 0; i < count; ++i) {
                            entries[i].peRed = colors[i * 4u + 2u];
                            entries[i].peGreen = colors[i * 4u + 1u];
                            entries[i].peBlue = colors[i * 4u];
                            entries[i].peFlags = 0;
                        }
                        entryCount = count;
                    }
                }
                std::fclose(file);
            }
        }
    }

    IDirectDrawPalette* palette = nullptr;
    const HRESULT result = draw->CreatePalette(
        4, entries.data(), &palette, nullptr);
    if (result != 0) return nullptr;
    (void)entryCount;
    return palette;
}

int FillBufferRect(IDirectDrawSurface7* surface, RECT* rect, DWORD color) {
    const DWORD fillColor = DDColorMatch(surface, color);
    std::array<DWORD, 25> effects{};
    effects[0] = 100;
    effects[20] = fillColor;
    const HRESULT result = CallSurface<HRESULT>(
        surface, 5, rect, static_cast<IDirectDrawSurface7*>(nullptr),
        static_cast<RECT*>(nullptr), DWORD{0x01000400u}, effects.data());
    return result != 0 ? 1 : 0;
}
