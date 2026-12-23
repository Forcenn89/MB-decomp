#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "../../gamepad.hpp"
#include "../../input_mapping.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#else
using BYTE = std::uint8_t;
using WORD = std::uint16_t;
using DWORD = std::uint32_t;
using LONG = std::int32_t;
using UINT = unsigned int;
using HWND = void*;
using HINSTANCE = void*;
using HKEY = void*;
#define HKEY_CURRENT_USER nullptr
#define WINAPI
struct RECT { LONG left, top, right, bottom; };
extern "C" unsigned long mciSendStringA(const char*, char*, unsigned int, HWND);
extern "C" UINT WINAPI mciGetDeviceIDA(const char*);
int wsprintfA(char*, const char*, int);
#endif

// These interfaces are a compatibility boundary for the recovered menu code.
// This executable does not instantiate DirectDraw or Direct3D interfaces.
struct D3DVECTOR { float x, y, z; };
inline D3DVECTOR MakeD3DVector(float x, float y, float z) { return {x,y,z}; }
struct D3DMATRIX {};

struct MenuBitmap {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels; // 0xAARRGGBB
    int pixelScale = 1; // Physical pixels per logical menu pixel.
    bool opaque = false;
};
using MenuBitmapLoader = std::function<MenuBitmap(WORD)>;
struct MenuModelChoices {
    std::array<std::string,2> hands{};
    std::array<std::string,2> bodies{};
};
struct MenuOptionsState {
    int musicVolume=100;
    bool fxaa=false,smaa=false,ambientOcclusion=false;
    bool dynamicLights=false,dynamicShadows=false,hdTextures=true;
};

class IDirectDrawSurface7 {
public:
    explicit IDirectDrawSurface7(MenuBitmap bitmap, bool immutableSprite = false);
    int Blt(const RECT* destination, IDirectDrawSurface7* source,
            const RECT* sourceRect, DWORD flags, void* effect);
    MenuBitmap bitmap;
    std::uint64_t revision=0;
private:
    struct FilteredFrame {
        int top, height;
        bool keyed;
        MenuBitmap image;
    };

    const MenuBitmap* GetDoubledFrame(int top, int height, bool keyed);
    bool immutableSprite_ = false;
    bool solidOpaque_ = false;
    std::size_t filteredPixelCount_ = 0;
    std::vector<FilteredFrame> filteredFrames_;
};
class JSurface {
public:
    JSurface(MenuBitmap bitmap, int colorKey);
    IDirectDrawSurface7* GetDDSurface() const;
    int GetWidth() const;
    int GetHeight() const;
    int UseColorKey() const;
    void ReplaceBitmap(MenuBitmap bitmap);
private:
    mutable IDirectDrawSurface7 surface_;
    int colorKey_;
};
class JSurfaceList {
public:
    explicit JSurfaceList(MenuBitmapLoader loader);
    int CreateSurface(WORD, int);
    void SetCustomBitmap(WORD,int,MenuBitmap);
    void DestroySurface(WORD);
    JSurface* GetByResId(WORD) const;
    void Reload();
private:
    struct Entry { std::unique_ptr<JSurface> surface; unsigned references = 0; bool customBitmap=false; };
    MenuBitmapLoader loader_;
    mutable std::unordered_map<WORD, Entry> entries_;
};

class JSprite {
public:
    JSprite(JSurfaceList*, unsigned short, int);
    virtual ~JSprite();
    float GetPosX() const; float GetPosY() const;
    int GetPosIntX() const; int GetPosIntY() const;
    int GetCenterIntX() const; int GetCenterIntY() const;
    int GetWidth() const; int GetHeight() const; int GetCurrentFrame() const; int GetNumFrames() const;
    void SetPosition(int, int); void SetPosX(int); void SetPosY(int);
    void ShiftPosX(float); void ShiftPosY(float); void SetCenterPos(int, int);
    void SetCurrentFrame(int); void IncrCurrentFrame(); void SetDrawSize(int, int);
    void Draw(IDirectDrawSurface7*); void DrawScale(IDirectDrawSurface7*, float);
    void DrawScaleX(IDirectDrawSurface7*, float); void DrawScaleY(IDirectDrawSurface7*, float);
    void DrawScaleXY(IDirectDrawSurface7*, float, float);
private:
    JSurfaceList* surfaceList; unsigned short resId; float posX, posY;
    int width, height, drawWidth, drawHeight, currentFrame, numFrames;
};
class JNumber {
public:
    JNumber(JSurfaceList*, unsigned short, int); virtual ~JNumber();
    void SetPosition(int,int); void SetDisplayZero(int); void SetNumDigits(int); void SetNumber(int);
    void Draw(IDirectDrawSurface7*); int GetPosX() const; int GetPosY() const;
    int GetDigitWidth() const; int GetWidth() const; int GetHeight() const;
private:
    JSprite* numberSprite; int posX,posY,displayZero,numDigits,number;
};

class JDInput {
public:
    void SetKey(int scanCode, bool down);
    void SetKeyMapping(const ::magebros::vulkan::KeyMapping& mapping);
    void SetGamepadStates(const std::array<::magebros::vulkan::GamepadState,8>& states);
    void Clear();
    void UpdateInputState();
    int GetKeyboardPressed(int scanCode) const;
    int GetPhysicalKeyboardPressed(int scanCode) const { return scanCode>=0 && scanCode<256 && pressed_[static_cast<std::size_t>(scanCode)]; }
    int GetActionPressed(int player,::magebros::vulkan::GameAction action) const;
    int GetActionState(int player,::magebros::vulkan::GameAction action,bool includeAnalog=true) const;
private:
    std::array<bool,256> held_{}, pending_{}, pressed_{};
    std::array<bool,256> gamepadHeld_{},gamepadPending_{},gamepadPressed_{};
    std::array<::magebros::vulkan::GamepadState,8> gamepads_{};
    std::array<::magebros::vulkan::GamepadState,2> playerGamepads_{};
    ::magebros::vulkan::KeyMapping mapping_=::magebros::vulkan::DefaultKeyMapping();
    std::array<std::array<bool,8>,2> actionHeld_{},actionPending_{},actionPressed_{};
    std::array<bool,2> actionInitialized_{};
    bool gamepadInitialized_=false;
    void RefreshMappedActions();
};
int CheckButtonPressed(JDInput*); int CheckUpPressed(JDInput*); int CheckDownPressed(JDInput*);
int CheckLeftPressed(JDInput*); int CheckRightPressed(JDInput*);
long Round(float); long GetMaxI(long, long); long GetMinI(long, long);

class JString {
public:
    explicit JString(const char* text = "") : value_(text ? text : "") {}
    const char* c_str() const { return value_.c_str(); }
private:
    std::string value_;
};
class JStringList {
public:
    void Append(const JString& value) { values_.push_back(value); }
    DWORD Count() const { return static_cast<DWORD>(values_.size()); }
    const JString& GetString(DWORD index) const { return values_.at(index); }
private:
    std::vector<JString> values_;
};
JString ConvertToFullPath(const JString&, int);
struct JMidiState;
class JMidiList {
public:
    explicit JMidiList(HWND); ~JMidiList();
    void Append(const char*); void Play(int); void Stop(); void Pause(); void Resume();
    void SetDirectory(const wchar_t*);
    void SetEnhancedMusicDirectory(const wchar_t*);
    void SetVolume(int percent);
    void Replay(); void Replay(DWORD);
private:
    HWND hWind; int reservedPaused, reservedCurrentMidiIndex; JMidiState* midiState;
};
int PlayMidi(HWND, const char*); int PauseMidi(); int ResumeMidi(HWND);
int StopMidi(); int ReplayMidi(HWND);
class JSoundList {
public:
    explicit JSoundList(HINSTANCE instance = nullptr,
                        std::filesystem::path assetDirectory = {});
    ~JSoundList();
    JSoundList(const JSoundList&) = delete;
    JSoundList& operator=(const JSoundList&) = delete;
    void PlayMono(WORD, float, int);
    void PlayStereo(WORD, float, float, int);
#ifdef MAGEBROS_ANALYSIS_TEST
    std::vector<WORD> TakeTestSounds() { auto out=std::move(testSounds_); testSounds_.clear(); return out; }
#endif
private:
#ifdef MAGEBROS_ANALYSIS_TEST
    std::vector<WORD> testSounds_;
#endif
    struct Playback;
    std::unique_ptr<Playback> playback_;
};

struct XLevelStatus {
    signed char currentWorld, currentLevel, maxSelWorld;
    signed char maxSelLevel[4], bossDefeated[4];
    void Reset(); int Valid() const; void IncreaseLevel(); void IncreaseWorld();
};
struct XHeroStatus {
    short gold; signed char life, magicPoint, magicLevel, wandType;
    void Reset(); int Valid() const;
};
struct XSaveData {
    signed char month,day; XLevelStatus levelStatus; XHeroStatus heroStatusA,heroStatusB;
    void Reset(); int Valid() const;
};
static_assert(sizeof(XSaveData)==26,"Save data must match the Windows game");

class MenuSaveStore {
public:
    struct Backend {
        std::function<bool(const std::string&,void*,std::size_t)> read;
        std::function<void(const std::string&,const void*,std::size_t)> write;
        std::function<bool(const std::string&)> erase;
        std::function<bool(const std::string&,MenuModelChoices&)> readModelChoices;
        std::function<void(const std::string&,const MenuModelChoices&)> writeModelChoices;
        std::function<bool(const std::string&)> eraseModelChoices;
        std::function<bool(const std::string&,int&)> readMusicVolume;
        std::function<void(const std::string&,int)> writeMusicVolume;
        std::function<bool(const std::string&)> eraseMusicVolume;
    };
    explicit MenuSaveStore(Backend backend={});
    bool Get(const std::string&, void*, std::size_t) const;
    bool Set(const std::string&, const void*, std::size_t);
    bool Remove(const std::string&);
    bool GetModelChoices(const std::string&,MenuModelChoices&) const;
    bool SetModelChoices(const std::string&,const MenuModelChoices&);
    bool GetMusicVolume(const std::string&,int&) const;
    bool SetMusicVolume(const std::string&,int);
    std::string TakeError();
private:
    Backend backend_;
    mutable std::string error_;
    std::unordered_map<std::string,std::vector<std::uint8_t>> values_;
    std::unordered_map<std::string,MenuModelChoices> modelChoices_;
    std::unordered_map<std::string,int> musicVolumes_;
};
class JWinReg {
public:
    void Create(HKEY, const JString&);
    int GetBinary(const JString&, unsigned char*, unsigned long);
    int DeleteValue(const JString&);
};

class XApplication;
class XProcessObject {
public:
    enum STATE : int { NON=0, FADEIN=1, FADEOUT=2, PROCESS=3 };
    explicit XProcessObject(XApplication*); virtual ~XProcessObject();
    virtual void ProcessFrame(DWORD); virtual void Render();
    XApplication* app;
    void StartProcess(int);
protected:
    void StartFadeIn(int); void StartFadeOut(int); void ProcessFadeIn(); void ProcessFadeOut(); void RenderFade();
    STATE state; unsigned int tick; JSprite* black[30]; int processType, processFinished;
};
class XLogoObject : public XProcessObject {
public:
    explicit XLogoObject(XApplication*);
    ~XLogoObject() override;
    void ProcessFrame(DWORD) override;
    void Render() override;
private:
    JSprite* logo;
};
class XStatusDisplay {
public:
    explicit XStatusDisplay(XApplication*); ~XStatusDisplay();
    void InitForSelLevel(); void ProcessFrame(); void Render(IDirectDrawSurface7*);
private:
    XApplication* app_;
    unsigned int localCounter_=0;
    JSprite *textLevel_, *textDash_, *iconA_, *iconB_, *lifeA_, *lifeB_, *goldA_, *goldB_, *heart_;
    JNumber *numWorld_, *numLevel_, *numGoldA_, *numGoldB_;
};
class XApplication {
public:
    enum STATE : int { NON=0, EXIT=1, IN_PROCESS=2, START_LOGO=3, START_TITLE=4,
        START_SELSLOT=5, START_SELLEVEL=6, START_GAME=7, START_REGINFO=8, START_ENDING=9 };
    XApplication(MenuBitmapLoader, HWND, HINSTANCE, MenuSaveStore&, bool disableIntro = true,
                 std::filesystem::path assetDirectory = {});
    ~XApplication();
    void FrameMove(DWORD); void Render(int fps = -1); void SetState(STATE);
    int GetScreenWidth() const { return 640; } int GetScreenHeight() const { return 480; }
    JDInput* GetDInput() { return &input_; } JMidiList* GetMidiList() { return &midi_; }
    JSoundList* GetSoundList() { return &sound_; } JSurfaceList* GetSurfaceList() { return &surfaces_; }
    XStatusDisplay* GetStatusDisplay() { return status_.get(); }
    IDirectDrawSurface7* GetBackBuffer() { return &backBuffer_; }
    XLevelStatus& GetLevelStatus() { return saveData_.levelStatus; }
    XHeroStatus& GetHeroStatus(int heroA) { return heroA ? saveData_.heroStatusA : saveData_.heroStatusB; }
    void SetSaveData(const XSaveData&); void DoSaveData();
    MenuModelChoices GetModelChoices() const { return modelChoices_; }
    bool SetModelChoices(const MenuModelChoices&);
    int GetMusicVolume() const { return musicVolume_; }
    bool SetMusicVolume(int);
    MenuOptionsState GetMenuOptions() const { return menuOptions_; }
    void SetMenuOptions(const MenuOptionsState&);
    void UpdateMenuOptions(const MenuOptionsState&);
    bool ConsumeMenuOptionsChanged();
    bool IsExitRequested() const { return state_ == EXIT; }
    bool ConsumeStartGameRequest();
    void RequestMapEditor() { mapEditorRequest_=true; }
    void RequestCustomMaps() { customMapsRequest_=true; }
    bool ConsumeMapEditorRequest() { bool v=mapEditorRequest_; mapEditorRequest_=false; return v; }
    bool ConsumeCustomMapsRequest() { bool v=customMapsRequest_; customMapsRequest_=false; return v; }
    STATE CurrentScreen() const { return screen_; }
    bool singlePlayer = true; int saveSlotNo = -1;
private:
    JDInput input_; JMidiList midi_; JSoundList sound_; JSurfaceList surfaces_;
    IDirectDrawSurface7 backBuffer_;
    std::unique_ptr<XStatusDisplay> status_;
    std::unique_ptr<XProcessObject> process_;
    std::unique_ptr<JSprite> fpsLabel_;
    std::unique_ptr<JNumber> fpsNumber_;
    XSaveData saveData_{}; MenuSaveStore& saves_; MenuModelChoices modelChoices_{};
    int musicVolume_=100;
    MenuOptionsState menuOptions_{};
    bool menuOptionsChanged_=false;
    STATE state_ = START_TITLE, screen_ = NON;
    bool firstTitle_ = true, startGameRequest_ = false;
    bool mapEditorRequest_=false, customMapsRequest_=false;
};

class XCamera {
public:
    explicit XCamera(XApplication*) {} void ResetForTitle() {} void DoSetTransform() {}
    D3DMATRIX GetViewMatrix() const { return {}; }
};
class JObject3D {
public:
    enum ALPHA_STATE { ALPHA_NONE=0, ALPHA_PARTICLE=1, ALPHA_TRANSPARENT=3 };
    enum FILTER_STATE { FILTER_NONE=0, FILTER_LINEAR=1 };
};
class JObject3D_Particle : public JObject3D {
public:
    JObject3D_Particle(XApplication*, float, float); ~JObject3D_Particle();
    void SetWorldPos(const D3DVECTOR&); void SetTexture(WORD); void UsePerspective(int) {}
    void SetFilterState(FILTER_STATE state) { filter_=state; }
    void SetAlphaState(ALPHA_STATE state) { alphaState_=state; }
    void SetAlphaFactor(float); void Render2(const D3DMATRIX&);
private:
    XApplication* app_; float width_,height_,alpha_=1.0f; D3DVECTOR pos_{}; WORD texture_=0;
    ALPHA_STATE alphaState_=ALPHA_PARTICLE;
    FILTER_STATE filter_=FILTER_NONE;
    MenuBitmap filteredTexture_;
    std::uint64_t filteredTextureRevision_=0;
};
class XTitleObject : public XProcessObject {
public:
    explicit XTitleObject(XApplication*); ~XTitleObject() override;
    void ProcessFrame(DWORD) override; void Render() override;
    void SkipInitialFade() { mainCursorPos=0; StartProcess(0); }
private:
    enum class Page { Main, StandardGame, Options };
    XCamera* camera; JSprite *cursorLeft,*cursorRight,*mainItems[5],*standardItems[3];
    JSprite *optionsHeading,*optionsBack,*optionsMusic,*optionsAa[3],*optionsToggles[4][2],*optionsVolume;
    JSprite *titleLogo,*titleBack,*textCopyright,*textUnreg;
    JObject3D_Particle *titleLogoLight,*mageA,*mageB;
    Page page; int mainCursorPos,standardCursorPos,optionsCursorPos;
    WORD volumeBitmapId; unsigned int localCounter;
};
class XSelectSlot : public XProcessObject {
public:
    explicit XSelectSlot(XApplication*); ~XSelectSlot() override;
    void ProcessFrame(DWORD) override; void Render() override; void _LoadSlots(); bool _DeleteSlot();
private:
    XCamera* camera; JSprite *cursorLeft,*cursorRight,*titleBack,*textUnreg,*textSelectSlot,*text1Player,*text2Players,*textEmpty,*textDate,*textLevel,*textDash,*textMonth,*textSlotNo,*bmpSlot[8],*menuBack;
    JNumber *numDay,*numWorld,*numLevel; JSprite *delTextAskDelete,*delMenuOkay,*delMenuCancel;
    JObject3D_Particle* delBack; int cursorPos,delCursorPos; unsigned int localCounter; int inAskDelete,slotEmpty[8]; XSaveData slotData[8];
};
class XSelectLevelObject : public XProcessObject {
public:
    explicit XSelectLevelObject(XApplication*); ~XSelectLevelObject() override;
    void ProcessFrame(DWORD) override; void Render() override;
private:
    XCamera* camera; JSprite *cursorLeft,*cursorRight,*cursorUp,*cursorDown,*menuItems[3],*titleBack,*textUnreg,*textWorldMap,*textWorld[4],*bmpDot,*bmpDotDash,*bmpCheck,*bmpScroll,*bmpMageIcon;
    int cursorPos; unsigned int localCounter; int inSelectLevel;
};
inline int RegInfo_Registered() { return 1; }
