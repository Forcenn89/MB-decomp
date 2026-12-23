#include "recovered_services.hpp"

void operator delete(void*, decltype(sizeof(0))) noexcept;

namespace {

constexpr UINT kImageBitmap = 0;
constexpr UINT kLoadCreatedibSection = 0x00002000u;
constexpr HRESULT kDdErrNotFound = static_cast<HRESULT>(0x887600ffu);
constexpr HRESULT kInvalidArgument = static_cast<HRESULT>(0x80070057u);
constexpr HRESULT kOutOfMemory = static_cast<HRESULT>(0x8007000eu);
constexpr HRESULT kFailure = static_cast<HRESULT>(0x80004005u);
constexpr HRESULT kNotImplemented = static_cast<HRESULT>(0x80004001u);

TextureContainer* g_textureHead = nullptr;

CD3DTextureManager g_StaticTextureEngine;

} // namespace

TextureContainer* FindTexture(WORD resId) {
    TextureContainer* texture = g_textureHead;
    while (texture != nullptr) {
        if (texture->m_wResId == resId) return texture;
        texture = texture->m_pNext;
    }
    return nullptr;
}

IDirectDrawSurface7* D3DTextr_GetSurface(WORD resId) {
    TextureContainer* texture = FindTexture(resId);
    return texture != nullptr ? texture->m_pddsSurface : nullptr;
}

HRESULT D3DTextr_Invalidate(WORD resId) {
    TextureContainer* texture = FindTexture(resId);
    if (texture == nullptr) return kDdErrNotFound;

    if (texture->m_pddsSurface != nullptr) {
        texture->m_pddsSurface->Release();
        texture->m_pddsSurface = nullptr;
    }
    return S_OK;
}

HRESULT D3DTextr_Restore(WORD resId, IDirect3DDevice7* pd3dDevice) {
    TextureContainer* texture = FindTexture(resId);
    if (texture == nullptr) return kDdErrNotFound;
    return texture->Restore(pd3dDevice);
}

HRESULT D3DTextr_InvalidateAllTextures() {
    for (TextureContainer* texture = g_textureHead; texture != nullptr;
         texture = texture->m_pNext) {
        if (texture->m_pddsSurface != nullptr) {
            texture->m_pddsSurface->Release();
            texture->m_pddsSurface = nullptr;
        }
    }
    return S_OK;
}

HRESULT D3DTextr_RestoreAllTextures(IDirect3DDevice7* pd3dDevice) {
    for (TextureContainer* texture = g_textureHead; texture != nullptr;
         texture = texture->m_pNext) {
        D3DTextr_Restore(texture->m_wResId, pd3dDevice);
    }
    return S_OK;
}

HRESULT D3DTextr_CreateTextureFromResource(WORD resId, DWORD dwFlags,
                                            DWORD dwStage) {
    if (resId == 0) return kInvalidArgument;
    if (FindTexture(resId) != nullptr) return S_OK;

    TextureContainer* texture = new TextureContainer(resId, dwStage, dwFlags);
    if (texture == nullptr) return kOutOfMemory;

    if (FAILED(texture->LoadImageData())) {
        delete texture;
        return kFailure;
    }

    if (texture->m_hbmBitmap != nullptr) {
        BITMAP bitmap;
        GetObjectA(texture->m_hbmBitmap, 0x18, &bitmap);
        texture->m_dwWidth = static_cast<DWORD>(bitmap.bmWidth);
        texture->m_dwHeight = static_cast<DWORD>(bitmap.bmHeight);
        texture->m_dwBPP = bitmap.bmBitsPixel;
    }
    return S_OK;
}

HRESULT D3DTextr_CreateEmptyTexture(WORD id, DWORD dwWidth, DWORD dwHeight,
                                    DWORD dwFlags, DWORD dwStage) {
    if (id == 0) return kInvalidArgument;
    if (FindTexture(id) != nullptr) return kFailure;

    TextureContainer* texture = new TextureContainer(id, dwStage, dwFlags);
    if (texture == nullptr) return kOutOfMemory;

    texture->m_dwWidth = dwWidth;
    texture->m_dwHeight = dwHeight;
    texture->m_dwBPP = 16;
    if ((texture->m_dwFlags & 4u) != 0) texture->m_dwBPP = 32;
    if ((dwFlags & 0x10u) != 0) texture->m_bHasAlpha = 1;
    return S_OK;
}

HRESULT D3DTextr_DestroyTexture(WORD resId) {
    TextureContainer* texture = FindTexture(resId);
    if (texture != nullptr) delete texture;
    return S_OK;
}

HRESULT TextureContainer::LoadImageData() {
    m_hbmBitmap = static_cast<HBITMAP>(LoadImageA(
        GetModuleHandleA(nullptr), MAKEINTRESOURCEA(m_wResId), kImageBitmap,
        0, 0, kLoadCreatedibSection));
    return m_hbmBitmap != nullptr ? S_OK : kNotImplemented;
}

TextureContainer::TextureContainer(WORD resId, DWORD dwStage, DWORD dwFlags)
    : m_pNext(g_textureHead),
      m_wResId(resId),
      m_dwWidth(0),
      m_dwHeight(0),
      m_dwStage(dwStage),
      m_dwBPP(0),
      m_dwFlags(dwFlags),
      m_bHasAlpha(0),
      m_pddsSurface(nullptr),
      m_hbmBitmap(nullptr),
      m_pRGBAData(nullptr) {
    g_textureHead = this;
}

TextureContainer::~TextureContainer() {
    if (m_pddsSurface != nullptr) {
        m_pddsSurface->Release();
        m_pddsSurface = nullptr;
    }
    if (m_pRGBAData != nullptr) {
        ::operator delete(m_pRGBAData, sizeof(DWORD));
        m_pRGBAData = nullptr;
    }
    DeleteObject(m_hbmBitmap);

    if (g_textureHead == this) {
        g_textureHead = m_pNext;
    } else {
        TextureContainer* previous = g_textureHead;
        while (previous != nullptr && previous->m_pNext != this) {
            previous = previous->m_pNext;
        }
        if (previous != nullptr) previous->m_pNext = m_pNext;
    }
}

CD3DTextureManager::CD3DTextureManager() = default;

CD3DTextureManager::~CD3DTextureManager() {
    while (g_textureHead != nullptr) delete g_textureHead;
}
