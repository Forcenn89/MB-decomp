#pragma once
// PDB-derived ABI declarations and class layouts shared by recovered source
// files. Method definitions live in recovered/src or in linked system libraries.
#ifdef MAGEBROS_ANALYSIS_TEST
#include "analysis_platform.hpp"
#else
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTDRAW_VERSION 0x0700
#define DIRECT3D_VERSION 0x0700
#ifndef DIRECTSOUND_VERSION
#define DIRECTSOUND_VERSION 0x0700
#endif
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <d3d.h>
#include <dxfile.h>
#include <dsound.h>
#endif

// Direct3D 7's D3DVECTOR is a plain SDK structure in the Windows build.
// Assign fields explicitly instead of relying on non-portable constructors.
inline D3DVECTOR MakeD3DVector(float x, float y, float z) noexcept {
    D3DVECTOR result;
    result.x = x;
    result.y = y;
    result.z = z;
    return result;
}

class XApplication;
class JDInput;
class JMidiList;
class JSoundList;
class JSurfaceList;
class JModelList;
class XStatusDisplay;
class JSprite;
class JNumber;
class XCamera;
class XMap;
class XWater;
class XShop;
class XHeroBase;
class XHeroA;
class JObject3D_Rect;
class JObject3D_Particle;
class JObject3D_Shadow;
class JObject3DX;
class XHeroB;
class XEnemyList;
class XCoinList;
class XTorchList;
class XPlatformList;
class XStaticObjList;
class XCandleList;
class XHeroFireList;
class XHeroFire;
class XBulletList;
class XParticleList;
class XBossBase;

struct XLevelStatus {
    signed char currentWorld, currentLevel, maxSelWorld;
    signed char maxSelLevel[4];
    signed char bossDefeated[4];
    void Reset();
    int Valid() const;
    void IncreaseLevel();
    void IncreaseWorld();
    int IsLastLevel() const;
    int IsLastWorld() const;
};
struct XHeroStatus {
    short gold;
    signed char life, magicPoint, magicLevel, wandType;
    void Reset();
    int Valid() const;
};
struct XSaveData {
    signed char month, day;
    XLevelStatus levelStatus;
    XHeroStatus heroStatusA, heroStatusB;
    void Reset();
    int Valid() const;
};
static_assert(sizeof(XLevelStatus) == 11, "PDB XLevelStatus");
static_assert(sizeof(XHeroStatus) == 6, "PDB XHeroStatus");
static_assert(sizeof(XSaveData) == 26, "PDB XSaveData");

// Complete 1224-byte x86 layout recovered from the matching PDB.
struct D3DEnum_DeviceInfo {
    char strDesc[40];
    GUID* pDeviceGUID;
    D3DDEVICEDESC7 ddDeviceDesc;
    BOOL bHardware;
    GUID* pDriverGUID;
    DDCAPS ddDriverCaps, ddHELCaps;
    DDSURFACEDESC2 ddsdFullscreenMode;
    BOOL bWindowed;
    GUID guidDevice, guidDriver;
    DDSURFACEDESC2* pddsdModes;
    DWORD dwNumModes, dwCurrentMode;
    BOOL bDesktopCompatible;
};

class CD3DFramework7 {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct FrameworkTestAccess;
#endif
private:
    HWND m_hWnd;
    BOOL m_bIsFullscreen,m_bIsStereo;
    DWORD m_dwRenderWidth,m_dwRenderHeight;
    RECT m_rcScreenRect;
    IDirectDraw7* m_pDD;
    IDirect3D7* m_pD3D;
    IDirect3DDevice7* m_pd3dDevice;
    IDirectDrawSurface7* m_pddsFrontBuffer;
    IDirectDrawSurface7* m_pddsBackBuffer;
    IDirectDrawSurface7* m_pddsBackBufferLeft;
    IDirectDrawSurface7* m_pddsZBuffer;
    DWORD m_dwDeviceMemType;
    HRESULT CreateZBuffer(GUID*);
    HRESULT CreateFullscreenBuffers(DDSURFACEDESC2*);
    HRESULT CreateWindowedBuffers();
    HRESULT CreateClipperForBackBuffer();
    HRESULT CreateDirectDraw(GUID*,DWORD);
    HRESULT CreateDirect3D(GUID*);
    HRESULT CreateEnvironment(GUID*,GUID*,DDSURFACEDESC2*,DWORD);
public:
    CD3DFramework7();
    ~CD3DFramework7();
    HRESULT Initialize(HWND, GUID*, GUID*, DDSURFACEDESC2*, DWORD);
    IDirectDraw7* GetDirectDraw();
    IDirect3D7* GetDirect3D();
    IDirect3DDevice7* GetD3DDevice();
    IDirectDrawSurface7* GetRenderSurface();
    IDirectDrawSurface7* GetRenderSurfaceLeft();
    HRESULT DestroyObjects();
    HRESULT RestoreSurfaces();
    HRESULT ShowFrame();
    HRESULT FlipToGDISurface(BOOL);
    void Move(int,int);
    DWORD GetRenderWidth() const;
    DWORD GetRenderHeight() const;
};

class CD3DApplication {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct RecoveryTestAccess;
#endif
private:
    CD3DFramework7* m_pFramework; // +0x004
    BOOL m_bActive, m_bReady, m_bFrameMoving, m_bSingleStep;
    DWORD m_dwBaseTime, m_dwStopTime, m_dwLastFrameTime;
    float m_fFPS;
    HRESULT Initialize3DEnvironment();
    HRESULT Change3DEnvironment();
    HRESULT Render3DEnvironment();
    void Cleanup3DEnvironment();
    void DisplayFrameworkError(HRESULT, DWORD);
protected:
    HWND m_hWnd; // +0x028
    D3DEnum_DeviceInfo* m_pDeviceInfo;
    IDirectDraw7* m_pDD;
    IDirect3D7* m_pD3D;
    IDirect3DDevice7* m_pd3dDevice;
    IDirectDrawSurface7* m_pddsRenderTarget;
    IDirectDrawSurface7* m_pddsRenderTargetLeft;
    DDSURFACEDESC2 m_ddsdRenderTarget;
    char* m_strWinClassName;
    char* m_strWindowTitle;
    BOOL m_bAppUseZBuffer, m_bShowStats, m_bUseAccelKeys, m_bStartHEL, m_bStartFullScreen;
    WORD m_wScreenWidth, m_wScreenHeight;
    HRESULT (*m_fnConfirmDevice)(DDCAPS*, D3DDEVICEDESC7*);
    // Slot order comes from LF_ONEMETHOD vtable byte offsets in the PDB.
    virtual HRESULT OneTimeSceneInit();       // vtbl +0x00
    virtual HRESULT InitDeviceObjects();      // vtbl +0x04
    virtual HRESULT DeleteDeviceObjects();    // vtbl +0x08
    virtual HRESULT Render();                 // vtbl +0x0c
    virtual HRESULT FrameMove(DWORD);         // vtbl +0x10
    virtual HRESULT RestoreSurfaces();        // vtbl +0x14
    virtual HRESULT FinalCleanup();           // vtbl +0x18
    virtual LRESULT OnQuerySuspend(DWORD);    // vtbl +0x1c
    virtual LRESULT OnResumeSuspend(DWORD);   // vtbl +0x20
    D3DMATRIX m_matLeftView, m_matRightView, m_matView;
    void UpdateStats();
public:
    CD3DApplication();
    virtual HRESULT Create(HINSTANCE, LPSTR);               // vtbl +0x24
    virtual int Run();                                     // vtbl +0x28
    virtual LRESULT MsgProc(HWND, UINT, WPARAM, LPARAM);     // vtbl +0x2c
    virtual void Pause(BOOL);                               // vtbl +0x30
    IDirect3DDevice7* GetD3DDevice() const;
    IDirectDraw7* GetDDraw() const;
    IDirectDrawSurface7* GetBackBuffer() const;
    int GetScreenWidth() const;
    int GetScreenHeight() const;
    int GetFPS() const;
    HWND GetHWND() const;
protected:
    void SetViewParams(D3DVECTOR* eye, D3DVECTOR* lookAt,
                       D3DVECTOR* up, float eyeDistance);
    void OutputText(DWORD x, DWORD y, char* text);
};

class XProcessObject {
public:
    enum STATE : int { NON=0, FADEIN=1, FADEOUT=2, PROCESS=3 };
    explicit XProcessObject(XApplication*);
    virtual ~XProcessObject();
    virtual void ProcessFrame(DWORD);
    virtual void Render();
    XApplication* app;
    // Public for the level transition helper in XGame.cpp.
    void StartProcess(int processType);
protected:
    void StartFadeIn(int processType);
    void StartFadeOut(int processType);
    void ProcessFadeIn();
    void ProcessFadeOut();
    void RenderFade();
    STATE state;
    unsigned int tick;
    JSprite* black[30];
    int processType, processFinished;
};

class XFPSDisplay {
public:
    explicit XFPSDisplay(XApplication*);
    virtual ~XFPSDisplay();
    void Render();
private:
    XApplication* app;
    JSprite* textFPS;
    JNumber* numFPS;
};

class XApplication : public CD3DApplication {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct RecoveryTestAccess;
#endif
public:
    enum STATE : int {
        NON=0, EXIT=1, IN_PROCESS=2, START_LOGO=3, START_TITLE=4,
        START_SELSLOT=5, START_SELLEVEL=6, START_GAME=7,
        START_REGINFO=8, START_ENDING=9
    };
    XApplication();
    virtual ~XApplication(); // vtbl +0x34
    void SetState(STATE);
    void SetBackgroundColor(DWORD);
    JDInput* GetDInput() const;
    JMidiList* GetMidiList() const;
    JSoundList* GetSoundList() const;
    JSurfaceList* GetSurfaceList() const;
    JModelList* GetModelList() const;
    XStatusDisplay* GetStatusDisplay() const;
    XLevelStatus& GetLevelStatus();
    XHeroStatus& GetHeroStatus(int heroA);
    void SetSaveData(const XSaveData& _saveData);
    void DoSaveData();
    void PlaySoundA(WORD resId, float soundPosZ, float cameraPosZ);
    void Debug_ShowSphere(const D3DVECTOR& pos, float radius);
    HRESULT Create(HINSTANCE, LPSTR) override;
    LRESULT MsgProc(HWND, UINT, WPARAM, LPARAM) override;
    bool singlePlayer;
    int saveSlotNo;
protected:
    HRESULT OneTimeSceneInit() override;
    HRESULT InitDeviceObjects() override;
    HRESULT DeleteDeviceObjects() override;
    HRESULT Render() override;
    HRESULT FrameMove(DWORD) override;
    HRESULT FinalCleanup() override;
    HRESULT RestoreSurfaces() override;
private:
    static HRESULT ConfirmDevice(DDCAPS*, D3DDEVICEDESC7*);
    void _DisableStickyKeys();
    void _RestoreStickyKeys();
    STATE state;
    DWORD backgroundColor;
    JDInput* dinput;
    JMidiList* midiList;
    JSoundList* soundList;
    JSurfaceList* surfaceList;
    JModelList* modelList;
    XProcessObject* processObj;
    XFPSDisplay* fpsDisplay;
    XStatusDisplay* statusDisplay;
    XSaveData saveData;
    STICKYKEYS prevStikeyKeys; // spelling retained from PDB
    FILTERKEYS prevFilterKeys;
    TOGGLEKEYS prevToggleKeys;
};

class XGameObject : public XProcessObject {
public:
    explicit XGameObject(XApplication*);
    ~XGameObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
    void InitLevel();
    void StartShopping();
    XHeroBase* GetCloserHero(const D3DVECTOR&) const;
    float FindDistanceToCloserHero(const D3DVECTOR&) const;
    float FindDistanceToCloserHeroXZ(const D3DVECTOR&) const;
    float FindDirToCloserHero(const D3DVECTOR&) const;

    XCamera* camera;
    XMap* map;
    XWater* water;
    XShop* shop;
    XHeroA* heroA;
    XHeroB* heroB;
    XEnemyList* enemyList;
    XCoinList* coinList;
    XTorchList* torchList;
    XPlatformList* platformList;
    XStaticObjList* staticObjList;
    XCandleList* candleList;
    XHeroFireList* heroFireList;
    XBulletList* bulletList;
    XParticleList* particleList;
    XBossBase* boss;
    int barrelCount;
};

class XTitleObject : public XProcessObject {
public:
    explicit XTitleObject(XApplication*);
    void SkipInitialFade() { cursorPos = 0; StartProcess(0); }
    ~XTitleObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    XCamera* camera;
    JSprite* cursorLeft;
    JSprite* cursorRight;
    JSprite* menuItems[3];
    JSprite* titleLogo;
    JSprite* titleBack;
    JSprite* textCopyright;
    JSprite* textUnreg;
    JObject3D_Particle* titleLogoLight;
    JObject3D_Particle* mageA;
    JObject3D_Particle* mageB;
    int cursorPos;
    unsigned int localCounter;
};

class XSelectSlot : public XProcessObject {
public:
    explicit XSelectSlot(XApplication*);
    ~XSelectSlot() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
    void _LoadSlots();
    bool _DeleteSlot();
private:
    XCamera* camera;
    JSprite* cursorLeft;
    JSprite* cursorRight;
    JSprite* titleBack;
    JSprite* textUnreg;
    JSprite* textSelectSlot;
    JSprite* text1Player;
    JSprite* text2Players;
    JSprite* textEmpty;
    JSprite* textDate;
    JSprite* textLevel;
    JSprite* textDash;
    JSprite* textMonth;
    JSprite* textSlotNo;
    JSprite* bmpSlot[8];
    JSprite* menuBack;
    JNumber* numDay;
    JNumber* numWorld;
    JNumber* numLevel;
    JSprite* delTextAskDelete;
    JSprite* delMenuOkay;
    JSprite* delMenuCancel;
    JObject3D_Particle* delBack;
    int cursorPos;
    int delCursorPos;
    unsigned int localCounter;
    int inAskDelete;
    int slotEmpty[8];
    XSaveData slotData[8];
};

class XSelectLevelObject : public XProcessObject {
public:
    explicit XSelectLevelObject(XApplication*);
    ~XSelectLevelObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    XCamera* camera;
    JSprite* cursorLeft;
    JSprite* cursorRight;
    JSprite* cursorUp;
    JSprite* cursorDown;
    JSprite* menuItems[3];
    JSprite* titleBack;
    JSprite* textUnreg;
    JSprite* textWorldMap;
    JSprite* textWorld[4];
    JSprite* bmpDot;
    JSprite* bmpDotDash;
    JSprite* bmpCheck;
    JSprite* bmpScroll;
    JSprite* bmpMageIcon;
    int cursorPos;
    unsigned int localCounter;
    int inSelectLevel;
};

class XLogoObject : public XProcessObject {
public:
    explicit XLogoObject(XApplication*);
    ~XLogoObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    XCamera* camera;
    JSprite* logo;
    JObject3D_Rect* backWhite;
};

class XRegisterInfoObject : public XProcessObject {
public:
    explicit XRegisterInfoObject(XApplication*);
    ~XRegisterInfoObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    XCamera* camera;
    JSprite* titleBack;
    JSprite* cursorLeft;
    JSprite* cursorRight;
    JSprite* menuBack;
    JSprite* regInfo;
    JSprite* screenShot[5];
    int screenPosX[5];
    unsigned int localCounter;
};

class XEndingObject : public XProcessObject {
public:
    enum CREDITSTATE : int {
        NONE = 0, WAIT1 = 1, APPEAR = 2, WAIT2 = 3,
        DISAPPEAR = 4, WAIT_FOR_INPUT = 5
    };
    explicit XEndingObject(XApplication*);
    ~XEndingObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    XCamera* camera;
    JSprite* filmUpper;
    JSprite* filmLower;
    JSprite* credit[4];
    JObject3D_Rect* wallLeft;
    JObject3D_Rect* wallRight;
    JObject3D_Rect* floor;
    JObject3DX* mageBodyA;
    JObject3DX* mageBodyB;
    JObject3DX* mageWandA;
    JObject3DX* mageWandB;
    JObject3D_Shadow* shadowA;
    JObject3D_Shadow* shadowB;
    float textureOffset;
    unsigned int localCounter;
    int creditIndex;
    int creditPosX;
    CREDITSTATE creditState;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(CD3DApplication) == 420, "PDB CD3DApplication");
static_assert(sizeof(CD3DFramework7) == 68, "PDB CD3DFramework7");
static_assert(sizeof(XApplication) == 536, "PDB XApplication");
static_assert(sizeof(XProcessObject) == 144, "PDB XProcessObject");
static_assert(sizeof(XGameObject) == 212, "PDB XGameObject");
static_assert(sizeof(XTitleObject) == 204, "PDB XTitleObject");
static_assert(sizeof(XSelectSlot) == 520, "PDB XSelectSlot");
static_assert(sizeof(XSelectLevelObject) == 236, "PDB XSelectLevelObject");
static_assert(sizeof(XLogoObject) == 156, "PDB XLogoObject");
static_assert(sizeof(XRegisterInfoObject) == 212, "PDB XRegisterInfoObject");
static_assert(sizeof(XEndingObject) == 228, "PDB XEndingObject");
#endif

void Randomize(); // original function at 0x00422780
