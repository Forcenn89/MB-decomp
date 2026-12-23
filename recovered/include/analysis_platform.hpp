#pragma once
// Only for local logic tests and syntax checks. Not a Windows/DirectX implementation.
// Production builds include the real Windows and legacy DirectX headers instead.
using DWORD = unsigned int;
using UINT = unsigned int;
using WORD = unsigned short;
using BYTE = unsigned char;
using BOOL = int;
using HRESULT = int;
using ULONG = unsigned int;
using LONG = int;
using INT_PTR = __INTPTR_TYPE__;
using WPARAM = __UINTPTR_TYPE__;
using LPARAM = INT_PTR;
using LRESULT = INT_PTR;
using LPSTR = char*;
using LPCSTR = const char*;
using LPCTSTR = const char*;
struct HWND__;
struct HINSTANCE__;
using HWND = HWND__*;
using HINSTANCE = HINSTANCE__*;
using HMODULE = HINSTANCE;
using HANDLE = void*;
using HACCEL = void*;
struct POINT { LONG x, y; };
struct SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay;
    WORD wHour, wMinute, wSecond, wMilliseconds;
};
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; };
struct STICKYKEYS { DWORD cbSize, dwFlags; };
struct FILTERKEYS { DWORD cbSize, dwFlags, iWaitMSec, iDelayMSec, iRepeatMSec, iBounceMSec; };
struct TOGGLEKEYS { DWORD cbSize, dwFlags; };
struct RECT { LONG left,top,right,bottom; };
struct DDPIXELFORMAT {
    DWORD dwSize,dwFlags,dwFourCC;
    union { DWORD dwRGBBitCount,dwZBufferBitDepth; };
    DWORD masks[4];
};
struct DDSCAPS2 { DWORD dwCaps,dwCaps2,dwCaps3,dwCaps4; };
struct DDSURFACEDESC2 {
    DWORD dwSize,dwFlags,dwHeight,dwWidth;
    LONG lPitch;
    DWORD dwBackBufferCount;
    union { DWORD dwMipMapCount,dwRefreshRate; };
    DWORD dwAlphaBitDepth,dwReserved;
    void* lpSurface;
    DWORD color_keys[8];
    DDPIXELFORMAT ddpfPixelFormat;
    DDSCAPS2 ddsCaps;
    DWORD dwTextureStage;
};
struct _D3DMATRIX {
    float values[16];
    _D3DMATRIX();
    _D3DMATRIX(float, float, float, float,
               float, float, float, float,
               float, float, float, float,
               float, float, float, float);
    float& operator()(int, int);
    const float& operator()(int, int) const;
};
using D3DMATRIX = _D3DMATRIX;
struct _D3DVECTOR {
    float x, y, z;
    _D3DVECTOR();
    _D3DVECTOR(float a, float b, float c);
    explicit _D3DVECTOR(float a) : x(a), y(a), z(a) {}
    _D3DVECTOR& operator*=(float);
    _D3DVECTOR& operator/=(float);
    _D3DVECTOR& operator-=(const _D3DVECTOR&);
    _D3DVECTOR& operator+=(const _D3DVECTOR&);
    float& operator[](int);
    const float& operator[](int) const;
};
using D3DVECTOR = _D3DVECTOR;
struct _D3DVERTEX {
    float x, y, z;
    float nx, ny, nz;
    float tu, tv;
    _D3DVERTEX();
};
using D3DVERTEX = _D3DVERTEX;
struct D3DMATERIAL7 { float values[17]; };
struct _D3DLVERTEX {
    float x, y, z;
    DWORD dwReserved;
    DWORD color, specular;
    float tu, tv;
    _D3DLVERTEX();
};
using D3DLVERTEX = _D3DLVERTEX;
struct D3DLIGHT7 { DWORD uninterpreted[26]; };
enum D3DLIGHTTYPE : int { ANALYSIS_LIGHT_DIRECTIONAL = 3 };
enum D3DRENDERSTATETYPE : int {};
enum D3DTEXTURESTAGESTATETYPE : int {};
enum D3DTRANSFORMSTATETYPE : int {};
enum D3DPRIMITIVETYPE : int {};
struct GUID { DWORD a; WORD b,c; BYTE d[8]; };
struct IDirectXFileObject;
struct IDirectXFileData;
struct IDirectXFileEnumObject;
#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE
#endif
enum DXFILELOADOPTIONS : int {
    DXFILELOAD_FROMFILE = 0,
    DXFILELOAD_FROMRESOURCE = 1
};
struct DXFILELOADRESOURCE { HMODULE hModule; LPCTSTR lpName; LPCTSTR lpType; };
struct IDirectXFileObject {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID&, void**) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetName(LPSTR, DWORD*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetId(GUID*) = 0;
};
struct IDirectXFileData : IDirectXFileObject {
    virtual HRESULT STDMETHODCALLTYPE GetData(LPCSTR, DWORD*, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetType(const GUID**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNextObject(IDirectXFileObject**) = 0;
};
struct IDirectXFileEnumObject {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID&, void**) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNextDataObject(IDirectXFileData**) = 0;
};
struct IDirectXFile {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID&, void**) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateEnumObject(void*, DXFILELOADOPTIONS,
                                                       IDirectXFileEnumObject**) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSaveObject(void*, DWORD, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE RegisterTemplates(void*, DWORD) = 0;
};
extern const GUID IID_IDirectXFileData;
HRESULT STDMETHODCALLTYPE DirectXFileCreate(IDirectXFile**);
struct IDirectSound;
struct DDCAPS { DWORD dwSize,dwCaps,dwCaps2; DWORD uninterpreted_tail[92]; };
struct D3DPRIMCAPS {
    DWORD dwSize, dwMiscCaps, dwRasterCaps, dwZCmpCaps;
    DWORD dwSrcBlendCaps, dwDestBlendCaps, dwAlphaCmpCaps, dwShadeCaps;
    DWORD dwTextureCaps, dwTextureFilterCaps, dwTextureBlendCaps, dwTextureAddressCaps;
    DWORD dwStippleWidth, dwStippleHeight;
};
struct D3DDEVICEDESC7 {
    DWORD dwDevCaps;
    D3DPRIMCAPS dpcLineCaps, dpcTriCaps;
    DWORD dwDeviceRenderBitDepth,dwDeviceZBufferBitDepth;
    DWORD dwMinTextureWidth,dwMinTextureHeight,dwMaxTextureWidth,dwMaxTextureHeight;
    DWORD dwMaxTextureRepeat,dwMaxTextureAspectRatio,dwMaxAnisotropy;
    float dvGuardBandLeft,dvGuardBandTop,dvGuardBandRight,dvGuardBandBottom,dvExtentsAdjust;
    DWORD dwStencilCaps,dwFVFCaps,dwTextureOpCaps;
    WORD wMaxTextureBlendStages,wMaxSimultaneousTextures;
    DWORD dwMaxActiveLights; float dvMaxVertexW;
    GUID deviceGUID;
    WORD wMaxUserClipPlanes,wMaxVertexBlendMatrices;
    DWORD dwVertexProcessingCaps,dwReserved1,dwReserved2,dwReserved3,dwReserved4;
};
struct D3DVIEWPORT7 { DWORD dwX,dwY,dwWidth,dwHeight;float dvMinZ,dvMaxZ; };
struct RGNDATAHEADER { DWORD dwSize,iType,nCount,nRgnSize;RECT rcBound; };
struct RGNDATA { RGNDATAHEADER rdh;char Buffer[1]; };
struct IDirectDrawClipper {
    HRESULT SetHWnd(DWORD,HWND);
    HRESULT SetClipList(RGNDATA*,DWORD);
    DWORD Release();
};
struct PALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; };
struct IDirectDrawPalette;
struct IDirectDrawSurface7 {
    HRESULT GetSurfaceDesc(DDSURFACEDESC2*);
    HRESULT Flip(IDirectDrawSurface7*,DWORD);
    HRESULT Blt(RECT*,IDirectDrawSurface7*,RECT*,DWORD,void*);
    HRESULT GetAttachedSurface(DDSCAPS2*,IDirectDrawSurface7**);
    DWORD AddRef(); DWORD Release();
    HRESULT AddAttachedSurface(IDirectDrawSurface7*);
    HRESULT SetClipper(IDirectDrawClipper*);
};
struct IDirectDraw7 {
    HRESULT TestCooperativeLevel();
    HRESULT SetCooperativeLevel(HWND,DWORD);
    HRESULT GetDisplayMode(DDSURFACEDESC2*);
    HRESULT GetCaps(DDCAPS*,DDCAPS*);
    HRESULT EnumDisplayModes(DWORD,DDSURFACEDESC2*,void*,HRESULT (*)(DDSURFACEDESC2*,void*));
    HRESULT RestoreAllSurfaces();
    HRESULT FlipToGDISurface();
    HRESULT QueryInterface(const GUID&,void**);
    HRESULT SetDisplayMode(DWORD,DWORD,DWORD,DWORD,DWORD);
    HRESULT CreateSurface(DDSURFACEDESC2*,IDirectDrawSurface7**,void*);
    HRESULT CreatePalette(DWORD,PALETTEENTRY*,IDirectDrawPalette**,void*);
    HRESULT CreateClipper(DWORD,IDirectDrawClipper**,void*);
    DWORD Release();
};
struct IDirect3DDevice7 {
    HRESULT Clear(DWORD, void*, DWORD, DWORD, float, DWORD);
    HRESULT BeginScene();
    HRESULT EndScene();
    HRESULT GetRenderState(D3DRENDERSTATETYPE, DWORD*);
    HRESULT SetRenderState(D3DRENDERSTATETYPE, DWORD);
    HRESULT GetTransform(D3DTRANSFORMSTATETYPE, D3DMATRIX*);
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE, const D3DMATRIX*);
    HRESULT SetTexture(DWORD, IDirectDrawSurface7*);
    HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE, DWORD, void*, DWORD,
                                 WORD*, DWORD, DWORD);
    HRESULT GetTextureStageState(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD*);
    HRESULT SetTextureStageState(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD);
    HRESULT SetLight(DWORD, const D3DLIGHT7*);
    HRESULT LightEnable(DWORD, BOOL);
    HRESULT SetViewport(D3DVIEWPORT7*);
    HRESULT GetCaps(D3DDEVICEDESC7*);
    HRESULT SetRenderTarget(IDirectDrawSurface7*,DWORD);
    HRESULT GetMaterial(D3DMATERIAL7*);
    HRESULT SetMaterial(D3DMATERIAL7*);
    DWORD Release();
};
using ZBUFFER_CALLBACK = HRESULT (*)(DDPIXELFORMAT*,void*);
struct IDirect3D7 {
    HRESULT CreateDevice(const GUID&,IDirectDrawSurface7*,IDirect3DDevice7**);
    HRESULT EnumDevices(HRESULT (*)(char*,char*,D3DDEVICEDESC7*,void*),void*);
    HRESULT EnumZBufferFormats(const GUID&,ZBUFFER_CALLBACK,void*);
    DWORD Release();
};
#define WINAPI
#define CALLBACK
#define FALSE 0
#define TRUE 1
constexpr DWORD ERROR_ALREADY_EXISTS = 183;
constexpr UINT MB_OK = 0;
constexpr UINT MB_ICONEXCLAMATION = 0x30;
constexpr UINT PM_NOREMOVE = 0;
constexpr UINT PM_REMOVE = 1;
constexpr UINT WM_QUIT = 0x12;
constexpr UINT WM_COMMAND = 0x111;
constexpr DWORD D3DCLEAR_TARGET = 1;
constexpr DWORD D3DCLEAR_ZBUFFER = 2;
#define FAILED(x) ((x) < 0)
#define SUCCEEDED(x) ((x) >= 0)
constexpr HRESULT S_OK = 0;
#define MAKEINTRESOURCEA(x) reinterpret_cast<char*>(static_cast<__UINTPTR_TYPE__>(x))
HANDLE CreateMutexA(void*, BOOL, const char*);
DWORD GetLastError();
void GetLocalTime(SYSTEMTIME*);
BOOL SystemParametersInfoA(UINT, UINT, void*, UINT);
int MessageBoxA(HWND, const char*, const char*, UINT);
BOOL ReleaseMutex(HANDLE);
BOOL CloseHandle(HANDLE);
HACCEL LoadAcceleratorsA(HINSTANCE, const char*);
BOOL PeekMessageA(MSG*, HWND, UINT, UINT, UINT);
BOOL GetMessageA(MSG*, HWND, UINT, UINT);
int TranslateAcceleratorA(HWND, HACCEL, MSG*);
BOOL TranslateMessage(const MSG*);
LRESULT DispatchMessageA(const MSG*);
BOOL DestroyWindow(HWND);
BOOL PostMessageA(HWND, UINT, WPARAM, LPARAM);
DWORD timeGetTime();
extern "C" DWORD mciSendStringA(const char*, char*, UINT, HWND);
using HMMIO = void*;
using FOURCC = DWORD;
using MMRESULT = UINT;
struct MMCKINFO {
    FOURCC ckid;
    DWORD cksize;
    FOURCC fccType;
    DWORD dwDataOffset;
    DWORD dwFlags;
};
constexpr UINT MMIO_ALLOCBUF = 0x00010000;
constexpr UINT MMIO_FINDRIFF = 0x0020;
constexpr UINT MMIO_FINDCHUNK = 0x0010;
extern "C" HMMIO mmioOpenA(char*, void*, UINT);
extern "C" MMRESULT mmioDescend(HMMIO, MMCKINFO*, MMCKINFO*, UINT);
extern "C" LONG mmioRead(HMMIO, char*, LONG);
extern "C" MMRESULT mmioAscend(HMMIO, MMCKINFO*, UINT);
extern "C" HRESULT DirectSoundCreate(const GUID*, IDirectSound**, void*);
using HRSRC = void*;
using HGLOBAL = void*;
HRSRC FindResourceA(HINSTANCE, const char*, const char*);
HGLOBAL LoadResource(HINSTANCE, HRSRC);
void* LockResource(HGLOBAL);
using HICON=void*;
using HCURSOR=void*;
using HBRUSH=void*;
using HMENU=void*;
using HGDIOBJ=void*;
using HDC=void*;
using HBITMAP=void*;
using COLORREF=DWORD;
struct RGBQUAD { BYTE rgbBlue,rgbGreen,rgbRed,rgbReserved; };
using WNDPROC=LRESULT (*)(HWND,UINT,WPARAM,LPARAM);
struct WNDCLASSA {
    UINT style;WNDPROC lpfnWndProc;int cbClsExtra,cbWndExtra;
    HINSTANCE hInstance;HICON hIcon;HCURSOR hCursor;HBRUSH hbrBackground;
    const char* lpszMenuName;const char* lpszClassName;
};
struct BITMAP {
    LONG bmType, bmWidth, bmHeight, bmWidthBytes;
    WORD bmPlanes, bmBitsPixel;
    void* bmBits;
};
HANDLE LoadImageA(HINSTANCE,const char*,UINT,int,int,UINT);
int GetObjectA(HGDIOBJ,int,void*);
BOOL DeleteObject(HGDIOBJ);
HDC CreateCompatibleDC(HDC);
HGDIOBJ SelectObject(HDC,HGDIOBJ);
BOOL DeleteDC(HDC);
BOOL StretchBlt(HDC,int,int,int,int,HDC,int,int,int,int,DWORD);
COLORREF GetPixel(HDC,int,int);
COLORREF SetPixel(HDC,int,int,COLORREF);
void OutputDebugStringA(const char*);
HICON LoadIconA(HINSTANCE,const char*);
HCURSOR LoadCursorA(HINSTANCE,const char*);
HGDIOBJ GetStockObject(int);
WORD RegisterClassA(const WNDCLASSA*);
HWND CreateWindowExA(DWORD,const char*,const char*,DWORD,int,int,int,int,HWND,HMENU,HINSTANCE,void*);
BOOL UpdateWindow(HWND);
BOOL SetRect(RECT*,int,int,int,int);
HMENU GetMenu(HWND);
LONG GetWindowLongA(HWND,int);
BOOL AdjustWindowRectEx(RECT*,DWORD,BOOL,DWORD);
int GetSystemMetrics(int);
BOOL SetWindowPos(HWND,HWND,int,int,int,int,UINT);
LRESULT DefWindowProcA(HWND,UINT,WPARAM,LPARAM);
BOOL DrawMenuBar(HWND);
BOOL RedrawWindow(HWND,const RECT*,void*,UINT);
BOOL GetClientRect(HWND,RECT*);
BOOL ClientToScreen(HWND,POINT*);
HRESULT DirectDrawCreateEx(GUID*,void**,const GUID&,void*);
UINT GetDIBColorTable(HDC,UINT,UINT,RGBQUAD*);
BOOL BitBlt(HDC,int,int,int,int,HDC,int,int,DWORD);

using HMONITOR=void*;
using DLGPROC=INT_PTR (CALLBACK *)(HWND,UINT,WPARAM,LPARAM);
LONG SetWindowLongA(HWND,int,LONG);
BOOL GetWindowRect(HWND,RECT*);
LRESULT SendMessageA(HWND,UINT,WPARAM,LPARAM);
void PostQuitMessage(int);
HCURSOR SetCursor(HCURSOR);
INT_PTR DialogBoxParamA(HINSTANCE,const char*,HWND,DLGPROC,LPARAM);
BOOL EndDialog(HWND,INT_PTR);
HINSTANCE GetModuleHandleA(const char*);
HWND GetForegroundWindow();
HWND GetDesktopWindow();
HWND GetDlgItem(HWND,int);
BOOL SetWindowTextA(HWND,const char*);
HINSTANCE ShellExecuteA(HWND,const char*,const char*,const char*,const char*,int);
DWORD GetModuleFileNameA(HINSTANCE,char*,DWORD);
struct HKEY__;
using HKEY=HKEY__*;
#define HKEY_CURRENT_USER reinterpret_cast<HKEY>(static_cast<INT_PTR>(static_cast<LONG>(0x80000001u)))
#define HKEY_LOCAL_MACHINE reinterpret_cast<HKEY>(static_cast<INT_PTR>(static_cast<LONG>(0x80000002u)))
LONG RegOpenKeyExA(HKEY,const char*,DWORD,DWORD,HKEY*);
LONG RegCreateKeyA(HKEY,const char*,HKEY*);
LONG RegCloseKey(HKEY);
LONG RegSetValueExA(HKEY,const char*,DWORD,DWORD,const BYTE*,DWORD);
LONG RegQueryValueExA(HKEY,const char*,DWORD*,DWORD*,BYTE*,DWORD*);
char* lstrcpynA(char*,const char*,int);
char* lstrcatA(char*,const char*);
int wsprintfA(char*,const char*,...);
HRESULT DirectDrawEnumerateExA(BOOL (CALLBACK *)(GUID*,char*,char*,void*,HMONITOR),void*,DWORD);
