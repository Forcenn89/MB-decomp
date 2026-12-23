#include "recovered_services.hpp"

JSurface::JSurface(CD3DApplication* _app, WORD _resId, int _useColorKey)
    : app(_app), resId(_resId), lpSurface(nullptr), width(-1), height(-1),
      useColorKey(_useColorKey), colorKey(0xffffffffu) {
    _Create();
}

JSurface::~JSurface() {
    if (lpSurface != nullptr) {
        lpSurface->Release();
        lpSurface = nullptr;
    }
}

WORD JSurface::GetResID() const { return resId; }
IDirectDrawSurface7* JSurface::GetDDSurface() const { return lpSurface; }
int JSurface::GetWidth() const { return width; }
int JSurface::GetHeight() const { return height; }
int JSurface::UseColorKey() const { return useColorKey; }

void JSurface::SetColorKey(DWORD _colorKey) {
    colorKey = _colorKey;
    if (useColorKey != 0) DDSetColorKey(lpSurface, colorKey);
}

int JSurface::Restore() {
    if (lpSurface != nullptr) {
        lpSurface->Release();
        lpSurface = nullptr;
    }
    _Create();
    return lpSurface != nullptr ? 1 : 0;
}

void JSurface::Invalidate() {
    if (lpSurface != nullptr) {
        lpSurface->Release();
        lpSurface = nullptr;
    }
}

void JSurface::_Create() {
    lpSurface = DDLoadBitmap(app->GetDDraw(), MAKEINTRESOURCEA(resId), width, height);
    if (useColorKey != 0) DDSetColorKey(lpSurface, colorKey);
}

JSurfaceList::JSurfaceList(CD3DApplication* _app)
    : app(_app), list(new JBaseList()) {}

JSurfaceList::~JSurfaceList() {
    DestroyAllSurfaces();
    if (list != nullptr) {
        delete list;
        list = nullptr;
    }
}

int JSurfaceList::CreateSurface(WORD resId, int useColorKey) {
    const int existingIndex = FindIndexOfResId(resId);
    (void)existingIndex;
    JSurface* surface = new JSurface(app, resId, useColorKey);
    if (surface == nullptr) return 0;
    if (surface->GetDDSurface() == nullptr) return 0;
    list->Append(surface);
    return 1;
}

void JSurfaceList::DestroySurface(WORD resId) {
    const int index = FindIndexOfResId(resId);
    if (index < 0) return;
    JSurface* surface = static_cast<JSurface*>(list->GetData(static_cast<DWORD>(index)));
    if (surface != nullptr) delete surface;
    surface = nullptr;
    list->Remove(static_cast<DWORD>(index));
}

void JSurfaceList::DestroyAllSurfaces() {
    for (DWORD i = 0; i < list->Count(); ++i) {
        JSurface* surface = static_cast<JSurface*>(list->GetData(i));
        if (surface != nullptr) delete surface;
        surface = nullptr;
    }
    list->Empty();
}

JSurface* JSurfaceList::GetByResId(WORD resId) const {
    ListItem* item = list->GetFirstItem();
    while (item != nullptr) {
        JSurface* surface = static_cast<JSurface*>(item->data);
        if (surface->GetResID() == resId) return surface;
        item = item->next;
    }
    return nullptr;
}

JSurface* JSurfaceList::GetByIndex(DWORD index) const {
    if (index >= list->Count()) return nullptr;
    return static_cast<JSurface*>(list->GetData(index));
}

int JSurfaceList::RestoreAllSurfaces() {
    int restored = 1;
    for (DWORD i = 0; i < list->Count(); ++i) {
        JSurface* surface = static_cast<JSurface*>(list->GetData(i));
        if (surface->Restore() == 0) {
            restored = 0;
            break;
        }
    }
    return restored;
}

void JSurfaceList::InvalidateAllSurfaces() {
    for (DWORD i = 0; i < list->Count(); ++i) {
        JSurface* surface = static_cast<JSurface*>(list->GetData(i));
        surface->Invalidate();
    }
}

int JSurfaceList::FindIndexOfResId(WORD resId) const {
    int index = 0;
    ListItem* item = list->GetFirstItem();
    while (item != nullptr) {
        JSurface* surface = static_cast<JSurface*>(item->data);
        if (surface->GetResID() == resId) return index;
        ++index;
        item = item->next;
    }
    return -1;
}
