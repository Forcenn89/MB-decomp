#include "compat/menu_compat.hpp"
#include "pause_menu.hpp"
#include "map_editor.hpp"
#include "level_music.hpp"
#include "player_characters.hpp"
#include "player_wands.hpp"
#include "player_character_labels.hpp"
#include "ui_font_art.hpp"
#include "asset_paths.hpp"
#include "file_saves.hpp"
#ifdef _WIN32
#include "asset_launcher.hpp"
#else
#include "../linux/platform.hpp"
#include "../linux/import_assets.hpp"
#include <clocale>
#endif
#include "startup_launcher.hpp"
#include "launcher_resource.h"
#include "level_shader_resource.h"
#include "runtime_diagnostics.hpp"
#include "../screen_layout.hpp"
#include "../bitmap_filter.hpp"
#include "../vulkan_renderer.hpp"
#include "../level/level_data.hpp"
#include "../level/ending_scene.hpp"
#include "../gameplay/legacy_compat.hpp"
#include "../gameplay/progress_transfer.hpp"
#include "../gameplay/render_snapshot.hpp"
#include "../x_model.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <shellapi.h>
#endif
#include <cwchar>
#include <optional>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <xinput.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>

// Some DirectInput header variants omit this standard data-format flag.
#ifndef DIDFT_OPTIONAL
#define DIDFT_OPTIONAL 0x80000000
#endif
#endif

namespace {
#ifndef _WIN32
using namespace magebros::vulkan;
#endif
namespace diagnostics=magebros::vulkan::runtime_diagnostics;
using Clock=std::chrono::steady_clock;
constexpr auto kGameTick=std::chrono::milliseconds(10);

class FpsCounter {
public:
    void Reset(Clock::time_point time, std::uint64_t frames) {
        start_ = time;
        frames_ = frames;
    }
    bool Sample(Clock::time_point now, std::uint64_t frames) {
        const double seconds = std::chrono::duration<double>(now - start_).count();
        if (seconds < 0.5) return false;
        const int next = static_cast<int>(std::lround(std::clamp((frames - frames_) / seconds, 0.0, 999.0)));
        Reset(now, frames);
        const bool changed = next != fps_;
        fps_ = next;
        return changed;
    }
    int Value() const { return fps_; }
private:
    Clock::time_point start_{};
    std::uint64_t frames_ = 0;
    int fps_ = 0;
};

#ifdef _WIN32
struct WindowOwner {
    HWND window=nullptr;
    ~WindowOwner(){if(window&&IsWindow(window))DestroyWindow(window);}
};

// Own the temporary monitor mode and restore it even when startup fails.
class FullscreenDisplayMode {
    std::wstring device_;
    DEVMODEW original_{};
    DEVMODEW requested_{};
    bool active_=false;
public:
    FullscreenDisplayMode(HMONITOR monitor, magebros::vulkan::PixelSize size, bool enabled) {
        if(!enabled)return;
        MONITORINFOEXW info{};info.cbSize=sizeof(info);
        if(!GetMonitorInfoW(monitor,reinterpret_cast<MONITORINFO*>(&info)))
            throw std::runtime_error("Cannot identify the fullscreen monitor.");
        device_=info.szDevice;
        original_.dmSize=sizeof(original_);
        if(!EnumDisplaySettingsW(device_.c_str(),ENUM_CURRENT_SETTINGS,&original_))
            throw std::runtime_error("Cannot read the current display mode.");
        requested_.dmSize=sizeof(requested_);
        requested_.dmPelsWidth=size.width;requested_.dmPelsHeight=size.height;
        // Leave scaling to the driver's aspect-ratio setting. DMDFO_CENTER
        // explicitly requests an unscaled image and overrides that setting.
        requested_.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT;
        if(ChangeDisplaySettingsExW(device_.c_str(),&requested_,nullptr,CDS_TEST|CDS_FULLSCREEN,nullptr)!=DISP_CHANGE_SUCCESSFUL)
            throw std::runtime_error("The selected fullscreen resolution is not supported by this monitor.");
        diagnostics::Write("Fullscreen scaling is controlled by the display driver.\r\n");
        if(!Activate())throw std::runtime_error("Cannot switch to the selected fullscreen resolution.");
    }
    FullscreenDisplayMode(const FullscreenDisplayMode&)=delete;
    ~FullscreenDisplayMode(){Restore();}
    bool Activate(){
        if(device_.empty()||active_)return true;
        active_=true;
        if(ChangeDisplaySettingsExW(device_.c_str(),&requested_,nullptr,CDS_FULLSCREEN,nullptr)==DISP_CHANGE_SUCCESSFUL)return true;
        active_=false;return false;
    }
    void Restore(){
        if(!active_)return;
        active_=false;
        if(ChangeDisplaySettingsExW(device_.c_str(),&original_,nullptr,0,nullptr)!=DISP_CHANGE_SUCCESSFUL)
            diagnostics::Write("Could not restore the previous display mode.\r\n");
    }
};

std::string ModelNameToUtf8(const std::wstring& name) {
    if(name.empty())return {};
    const int sourceLength=static_cast<int>(name.size());
    const int length=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.data(),sourceLength,
                                         nullptr,0,nullptr,nullptr);
    if(length<=0)throw std::runtime_error("Cannot encode player model name.");
    std::string result(static_cast<std::size_t>(length),'\0');
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.data(),sourceLength,
                           result.data(),length,nullptr,nullptr)!=length)
        throw std::runtime_error("Cannot encode player model name.");
    return result;
}

std::wstring ModelNameFromUtf8(const std::string& name) {
    if(name.empty())return {};
    const int sourceLength=static_cast<int>(name.size());
    const int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),sourceLength,nullptr,0);
    if(length<=0)throw std::runtime_error("Cannot decode saved player model name.");
    std::wstring result(static_cast<std::size_t>(length),L'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),sourceLength,result.data(),length)!=length)
        throw std::runtime_error("Cannot decode saved player model name.");
    return result;
}

#else
struct WindowOwner {
    HWND window=nullptr;
    ~WindowOwner(){if(window)SDL_DestroyWindow(static_cast<SDL_Window*>(window));}
};
std::string ModelNameToUtf8(const std::wstring& name){return Utf8(name);}
std::wstring ModelNameFromUtf8(const std::string& name){return Wide(name);}
bool GetClientRect(HWND window,RECT* size){
    int w=0,h=0;SDL_Vulkan_GetDrawableSize(static_cast<SDL_Window*>(window),&w,&h);
    *size={0,0,w,h};return true;
}
void WaitMessage(){SDL_Delay(20);}
#endif

std::wstring DisplayPath(const std::filesystem::path& path) {
#ifdef _WIN32
    return path.wstring();
#else
    return Wide(path.u8string());
#endif
}
std::filesystem::path NamedPath(const std::wstring& name) {
#ifdef _WIN32
    return name;
#else
    return std::filesystem::u8path(Utf8(name));
#endif
}
struct WindowState {
    XApplication* app=nullptr;
    magebros::vulkan::legacy::Runtime* gameplay=nullptr;
    const magebros::vulkan::KeyMapping* keyMapping=nullptr;
    bool levelActive=false,restartLevel=false,traceMenuReturn=false;
    bool mapNameInput=false;
    std::wstring pendingNameInput;
    int musicVolume=100;
    bool fullscreen=false;
#ifdef _WIN32
    FullscreenDisplayMode* displayMode=nullptr;
#endif
    magebros::vulkan::LevelTransition transition;
    magebros::vulkan::PauseMenu pause;
};

void ClearLevelControls(WindowState& state) {
    state.gameplay->ClearInput();
    state.app->GetDInput()->Clear();
}

void OpenLevelPause(WindowState& state) {
    if(state.transition.Outcome()!=magebros::vulkan::LevelOutcome::Playing||!state.pause.Open())return;
    ClearLevelControls(state);
    state.restartLevel=false;
    diagnostics::Mark("pause.open");
}

#ifdef _WIN32
float NormalizeThumbAxis(SHORT value,SHORT deadZone) {
    if(value>deadZone)return static_cast<float>(value-deadZone)/(32767.0f-deadZone);
    if(value< -deadZone)return static_cast<float>(value+deadZone)/(32768.0f-deadZone);
    return 0.0f;
}

class XInputReader {
public:
    explicit XInputReader(bool enabled) {
        if(!enabled)return;
        for(const char* name:{"xinput1_4.dll","xinput9_1_0.dll"}){
            module_=LoadLibraryA(name);
            if(!module_)continue;
            getState_=reinterpret_cast<GetState>(GetProcAddress(module_,"XInputGetState"));
            if(getState_)break;
            FreeLibrary(module_);module_=nullptr;
        }
    }
    ~XInputReader(){if(module_)FreeLibrary(module_);}
    XInputReader(const XInputReader&)=delete;
    XInputReader& operator=(const XInputReader&)=delete;

    std::array<magebros::vulkan::GamepadState,4> Read(Clock::time_point now) {
        std::array<magebros::vulkan::GamepadState,4> result{};
        if(!getState_)return result;
        for(DWORD player=0;player<result.size();++player){
            if(now<retryAfter_[player])continue;
            XINPUT_STATE sample{};
            if(getState_(player,&sample)!=ERROR_SUCCESS){
                retryAfter_[player]=now+std::chrono::milliseconds(1500+player*100);
                continue;
            }
            auto& pad=result[player];pad.connected=true;
            pad.x=NormalizeThumbAxis(sample.Gamepad.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            pad.y=NormalizeThumbAxis(sample.Gamepad.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            pad.rightX=NormalizeThumbAxis(sample.Gamepad.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
            pad.rightY=NormalizeThumbAxis(sample.Gamepad.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
            const auto buttons=sample.Gamepad.wButtons;
            pad.api=1;pad.deviceSlot=static_cast<std::uint8_t>(player);pad.rawButtons=buttons;
            pad.leftTrigger=sample.Gamepad.bLeftTrigger;pad.rightTrigger=sample.Gamepad.bRightTrigger;
            if((buttons&XINPUT_GAMEPAD_X)||sample.Gamepad.bRightTrigger>=30)pad.buttons|=magebros::vulkan::kGamepadFire;
            if(buttons&XINPUT_GAMEPAD_A)pad.buttons|=magebros::vulkan::kGamepadJump|magebros::vulkan::kGamepadConfirm;
            if(buttons&XINPUT_GAMEPAD_START)pad.buttons|=magebros::vulkan::kGamepadConfirm;
            if(buttons&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK))pad.buttons|=magebros::vulkan::kGamepadCancel;
            if(buttons&XINPUT_GAMEPAD_DPAD_LEFT)pad.directions|=magebros::vulkan::kGamepadLeft;
            if(buttons&XINPUT_GAMEPAD_DPAD_RIGHT)pad.directions|=magebros::vulkan::kGamepadRight;
            if(buttons&XINPUT_GAMEPAD_DPAD_UP)pad.directions|=magebros::vulkan::kGamepadUp;
            if(buttons&XINPUT_GAMEPAD_DPAD_DOWN)pad.directions|=magebros::vulkan::kGamepadDown;
        }
        return result;
    }
private:
    using GetState=DWORD (WINAPI *)(DWORD,XINPUT_STATE*);
    HMODULE module_=nullptr;
    GetState getState_=nullptr;
    std::array<Clock::time_point,4> retryAfter_{};
};

float NormalizeDirectInputAxis(LONG value) {
    value=(std::clamp)(value,-1000L,1000L);
    constexpr LONG deadZone=180;
    if(value>deadZone)return static_cast<float>(value-deadZone)/(1000.0f-deadZone);
    if(value< -deadZone)return static_cast<float>(value+deadZone)/(1000.0f-deadZone);
    return 0.0f;
}

class DirectInputReader {
    struct State { LONG x=0,y=0;DWORD pov[4]{};BYTE buttons[32]{}; };
    struct Device { IDirectInputDevice8A* handle=nullptr; };
    static constexpr std::size_t kMaxDevices=4;

    static const GUID& InputInterfaceId(){
        static const GUID value={0xbf798031,0x483a,0x4da2,{0xaa,0x99,0x5d,0x64,0xed,0x36,0x97,0x00}};
        return value;
    }
    static const GUID& AxisXId(){
        static const GUID value={0xa36d02e0,0xc9f3,0x11cf,{0xbf,0xc7,0x44,0x45,0x53,0x54,0x00,0x00}};
        return value;
    }
    static const GUID& AxisYId(){
        static const GUID value={0xa36d02e1,0xc9f3,0x11cf,{0xbf,0xc7,0x44,0x45,0x53,0x54,0x00,0x00}};
        return value;
    }
    static const GUID& PovId(){
        static const GUID value={0xa36d02f2,0xc9f3,0x11cf,{0xbf,0xc7,0x44,0x45,0x53,0x54,0x00,0x00}};
        return value;
    }
    static const GUID& ButtonId(){
        static const GUID value={0xa36d02f0,0xc9f3,0x11cf,{0xbf,0xc7,0x44,0x45,0x53,0x54,0x00,0x00}};
        return value;
    }

public:
    DirectInputReader(HWND window,bool enabled):window_(window) {
        if(!enabled)return;
        module_=LoadLibraryA("dinput8.dll");
        if(!module_)return;
        const auto create=reinterpret_cast<CreateInput>(GetProcAddress(module_,"DirectInput8Create"));
        if(!create||FAILED(create(GetModuleHandleA(nullptr),DIRECTINPUT_VERSION,
                                  InputInterfaceId(),reinterpret_cast<void**>(&input_),nullptr))){
            input_=nullptr;return;
        }
        BuildFormat();
        input_->EnumDevices(DI8DEVCLASS_GAMECTRL,&Enumerate,this,DIEDFL_ATTACHEDONLY);
    }
    ~DirectInputReader(){
        for(auto& device:devices_)if(device.handle){device.handle->Unacquire();device.handle->Release();}
        if(input_)input_->Release();
        if(module_)FreeLibrary(module_);
    }
    DirectInputReader(const DirectInputReader&)=delete;
    DirectInputReader& operator=(const DirectInputReader&)=delete;

    std::array<magebros::vulkan::GamepadState,4> Read(){
        std::array<magebros::vulkan::GamepadState,4> result{};
        for(std::size_t i=0;i<devices_.size()&&i<result.size();++i){
            auto* device=devices_[i].handle;
            if(!device)continue;
            HRESULT hr=device->Poll();
            if(hr==DIERR_INPUTLOST||hr==DIERR_NOTACQUIRED){
                (void)device->Acquire();hr=device->Poll();
            }
            State sample{};for(auto& value:sample.pov)value=0xffffffffu;
            hr=device->GetDeviceState(sizeof(sample),&sample);
            if(hr==DIERR_INPUTLOST||hr==DIERR_NOTACQUIRED){
                (void)device->Acquire();(void)device->Poll();
                hr=device->GetDeviceState(sizeof(sample),&sample);
            }
            if(FAILED(hr))continue;
            auto& pad=result[i];pad.connected=true;pad.api=2;pad.deviceSlot=static_cast<std::uint8_t>(i+4);
            pad.x=NormalizeDirectInputAxis(sample.x);pad.y=NormalizeDirectInputAxis(sample.y);
            for(std::size_t button=0;button<32;++button)
                if(sample.buttons[button]&0x80)pad.rawButtons|=std::uint32_t{1}<<button;
            if(sample.buttons[0]&0x80)pad.buttons|=magebros::vulkan::kGamepadFire;
            if(sample.buttons[1]&0x80)pad.buttons|=magebros::vulkan::kGamepadJump|magebros::vulkan::kGamepadConfirm;
            if(sample.buttons[2]&0x80)pad.buttons|=magebros::vulkan::kGamepadCancel;
            if(sample.buttons[3]&0x80)pad.buttons|=magebros::vulkan::kGamepadConfirm;
            if(sample.buttons[6]&0x80)pad.buttons|=magebros::vulkan::kGamepadCancel;
            if(sample.buttons[7]&0x80)pad.buttons|=magebros::vulkan::kGamepadConfirm;
            const DWORD pov=sample.pov[0];
            if(pov!=0xffffffffu){
                if(pov<2250u||pov>=33750u)pad.directions|=magebros::vulkan::kGamepadUp;
                if(pov>=6750u&&pov<15750u)pad.directions|=magebros::vulkan::kGamepadRight;
                if(pov>=15750u&&pov<24750u)pad.directions|=magebros::vulkan::kGamepadDown;
                if(pov>=24750u&&pov<33750u)pad.directions|=magebros::vulkan::kGamepadLeft;
            }
            pad.rawPovDirections=pad.directions;
        }
        return result;
    }

private:
    using CreateInput=HRESULT (WINAPI *)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
    HWND window_=nullptr;
    HMODULE module_=nullptr;
    IDirectInput8A* input_=nullptr;
    std::array<DIOBJECTDATAFORMAT,38> objects_{};
    DIDATAFORMAT format_{};
    std::vector<Device> devices_;

    void BuildFormat(){
        objects_[0]={&AxisXId(),static_cast<DWORD>(offsetof(State,x)),
                     DIDFT_ABSAXIS|DIDFT_ANYINSTANCE|DIDFT_OPTIONAL,0};
        objects_[1]={&AxisYId(),static_cast<DWORD>(offsetof(State,y)),
                     DIDFT_ABSAXIS|DIDFT_ANYINSTANCE|DIDFT_OPTIONAL,0};
        for(DWORD i=0;i<4;++i)
            objects_[2+i]={&PovId(),static_cast<DWORD>(offsetof(State,pov)+i*sizeof(DWORD)),
                           DIDFT_POV|DIDFT_MAKEINSTANCE(i)|DIDFT_OPTIONAL,0};
        for(DWORD i=0;i<32;++i)
            objects_[6+i]={&ButtonId(),static_cast<DWORD>(offsetof(State,buttons)+i),
                           DIDFT_BUTTON|DIDFT_MAKEINSTANCE(i)|DIDFT_OPTIONAL,0};
        format_.dwSize=sizeof(format_);format_.dwObjSize=sizeof(DIOBJECTDATAFORMAT);
        format_.dwFlags=DIDF_ABSAXIS;format_.dwDataSize=sizeof(State);
        format_.dwNumObjs=static_cast<DWORD>(objects_.size());format_.rgodf=objects_.data();
    }

    static BOOL CALLBACK Enumerate(const DIDEVICEINSTANCEA* instance,VOID* context){
        auto* self=static_cast<DirectInputReader*>(context);
        if(!self||!instance||self->devices_.size()>=kMaxDevices)return DIENUM_STOP;
        // XInput devices are also exposed by DirectInput on many Windows
        // drivers. Skip only devices explicitly advertised as XInput so
        // other Microsoft DirectInput controllers remain available.
        std::string name(instance->tszInstanceName);
        std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return static_cast<char>(std::toupper(c));});
        if(name.find("XINPUT")!=std::string::npos)return DIENUM_CONTINUE;
        IDirectInputDevice8A* device=nullptr;
        if(FAILED(self->input_->CreateDevice(instance->guidInstance,&device,nullptr))||!device)
            return DIENUM_CONTINUE;
        if(FAILED(device->SetDataFormat(&self->format_))||
           FAILED(device->SetCooperativeLevel(self->window_,DISCL_BACKGROUND|DISCL_NONEXCLUSIVE))){
            device->Release();return DIENUM_CONTINUE;
        }
        DIPROPRANGE range{};range.diph.dwSize=sizeof(range);range.diph.dwHeaderSize=sizeof(range.diph);
        range.diph.dwObj=static_cast<DWORD>(offsetof(State,x));range.diph.dwHow=DIPH_BYOFFSET;
        range.lMin=-1000;range.lMax=1000;
        (void)device->SetProperty(DIPROP_RANGE,&range.diph);
        range.diph.dwObj=static_cast<DWORD>(offsetof(State,y));
        (void)device->SetProperty(DIPROP_RANGE,&range.diph);
        (void)device->Acquire();
        self->devices_.push_back({device});
        return self->devices_.size()<kMaxDevices?DIENUM_CONTINUE:DIENUM_STOP;
    }
};

std::array<magebros::vulkan::GamepadState,8> MergeControllers(
    const std::array<magebros::vulkan::GamepadState,4>& xinput,
    const std::array<magebros::vulkan::GamepadState,4>& directInput){
    std::array<magebros::vulkan::GamepadState,8> result{};std::size_t next=0;
    for(const auto& pad:xinput)if(pad.connected&&next<result.size())result[next++]=pad;
    for(const auto& pad:directInput)if(pad.connected&&next<result.size())result[next++]=pad;
    return result;
}

#endif

std::array<magebros::vulkan::GamepadState,2> AssignPlayers(
    const std::array<magebros::vulkan::GamepadState,8>& connected,
    const magebros::vulkan::KeyMapping& mapping) {
    std::array<magebros::vulkan::GamepadState,2> players{};
    std::array<bool,8> used{};
    for(std::size_t player=0;player<players.size();++player)
        for(std::size_t index=0;index<connected.size();++index)
            if(connected[index].connected&&!used[index]&&connected[index].deviceSlot==mapping.players[player].controllerSlot){
                players[player]=connected[index];used[index]=true;break;
            }
    for(std::size_t player=0;player<players.size();++player){
        if(players[player].connected)continue;
        for(std::size_t index=0;index<connected.size();++index)
            if(connected[index].connected&&!used[index]){
                players[player]=connected[index];used[index]=true;break;
            }
    }
    return players;
}
struct ApplicationBinding {
    WindowState& state;
    ~ApplicationBinding() { state.app=nullptr; }
};

std::optional<MenuBitmap> LoadUiFontBitmap(HINSTANCE instance,
                                           const std::filesystem::path& assetDirectory,
                                           WORD id,bool hdTextures);

MenuBitmap LoadBitmapFile(const std::filesystem::path& assetDirectory,WORD id,bool hdTextures=true) {
    const auto originalFile=magebros::vulkan::AssetBitmapPath(assetDirectory,id);
    auto file=magebros::vulkan::TextureBitmapPath(assetDirectory,id,hdTextures);
    bool usingEnhanced=file!=originalFile;
#ifdef _WIN32
    HBITMAP bitmap=static_cast<HBITMAP>(LoadImageW(nullptr,file.c_str(),IMAGE_BITMAP,0,0,
                                                   LR_LOADFROMFILE|LR_CREATEDIBSECTION));
    if(!bitmap&&usingEnhanced){
        usingEnhanced=false;
        file=originalFile;
        bitmap=static_cast<HBITMAP>(LoadImageW(nullptr,file.c_str(),IMAGE_BITMAP,0,0,
                                               LR_LOADFROMFILE|LR_CREATEDIBSECTION));
    }
    if(!bitmap)throw std::runtime_error("Cannot load bitmap resource "+std::to_string(id));
    BITMAP dimensions{};
    if(GetObjectA(bitmap,sizeof(dimensions),&dimensions)!=sizeof(dimensions)||dimensions.bmWidth<=0||dimensions.bmHeight<=0){
        DeleteObject(bitmap);throw std::runtime_error("Invalid bitmap resource "+std::to_string(id));
    }
    MenuBitmap image;
    image.width=dimensions.bmWidth;image.height=dimensions.bmHeight;
    if(usingEnhanced){
        HBITMAP original=static_cast<HBITMAP>(LoadImageW(nullptr,originalFile.c_str(),IMAGE_BITMAP,0,0,
                                                         LR_LOADFROMFILE|LR_CREATEDIBSECTION));
        if(original){
            BITMAP originalDimensions{};
            if(GetObjectA(original,sizeof(originalDimensions),&originalDimensions)==sizeof(originalDimensions)&&
               originalDimensions.bmWidth>0&&originalDimensions.bmHeight>0&&
               image.width%originalDimensions.bmWidth==0&&image.height%originalDimensions.bmHeight==0){
                const int scaleX=image.width/originalDimensions.bmWidth;
                const int scaleY=image.height/originalDimensions.bmHeight;
                if(scaleX==scaleY&&scaleX>=1)image.pixelScale=scaleX;
            }
            DeleteObject(original);
        }
    }
    image.pixels.resize(static_cast<std::size_t>(image.width)*image.height);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width;
    info.bmiHeader.biHeight=-image.height;info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    HDC dc=GetDC(nullptr);
    if(!dc){DeleteObject(bitmap);throw std::runtime_error("Cannot acquire bitmap conversion device context.");}
    const int rows=GetDIBits(dc,bitmap,0,static_cast<UINT>(image.height),image.pixels.data(),&info,DIB_RGB_COLORS);
    ReleaseDC(nullptr,dc);DeleteObject(bitmap);
    if(rows!=image.height)throw std::runtime_error("Cannot decode bitmap resource "+std::to_string(id));
    for(auto& pixel:image.pixels)pixel|=0xff000000u;
    image.opaque=true;
    return image;
#else
    MenuBitmap image;
    try{image=LinuxBitmap(file);}catch(...){if(!usingEnhanced)throw;usingEnhanced=false;image=LinuxBitmap(originalFile);}
    if(usingEnhanced){
        try{
            const auto original=LinuxBitmap(originalFile);
            if(image.width%original.width==0&&image.height%original.height==0){
                const int sx=image.width/original.width,sy=image.height/original.height;
                if(sx==sy&&sx>=1)image.pixelScale=sx;
            }
        }catch(...){}
    }
    return image;
#endif
}

MenuBitmap LoadResourceBitmap(HINSTANCE instance,const std::filesystem::path& assetDirectory,WORD id,bool hdTextures=true) {
    if(auto fontBitmap=LoadUiFontBitmap(instance,assetDirectory,id,hdTextures))return std::move(*fontBitmap);
    return LoadBitmapFile(assetDirectory,id,hdTextures);
}

std::string LoadRawResource(HINSTANCE instance,const std::filesystem::path& assetDirectory,WORD id) {
#ifdef _WIN32
    const auto file=magebros::vulkan::AssetRawPath(assetDirectory,id);
#else
    const auto file=id==magebros::vulkan::kPauseAtlasId?ExecutableDirectory()/"linux-data/pause_text.rgba":
        id==magebros::vulkan::kUiFontAtlasId?ExecutableDirectory()/"linux-data/ui_font_text.rgba":
        magebros::vulkan::AssetRawPath(assetDirectory,id);
#endif
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if(!input)throw std::runtime_error("Cannot find extracted game resource "+std::to_string(id));
    const auto end=input.tellg();
    const auto byteCount=static_cast<std::streamoff>(end);
    if(byteCount<=0||byteCount>64*1024*1024)throw std::runtime_error("Invalid extracted game resource "+std::to_string(id));
    std::string bytes(static_cast<std::size_t>(byteCount),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("Cannot read extracted game resource "+std::to_string(id));
    return bytes;
}

std::unordered_map<WORD,MenuBitmap> DecodeUiFontAtlas(std::string_view bytes){
    constexpr std::string_view magic("MBUIFN1\0",8);
    if(bytes.size()<10||bytes.substr(0,8)!=magic)
        throw std::runtime_error("The baked Anton text resource has an invalid header.");
    const auto u16=[&](std::size_t at){
        return static_cast<std::uint16_t>(static_cast<unsigned char>(bytes[at])|
            (static_cast<unsigned char>(bytes[at+1])<<8));
    };
    const auto u32=[&](std::size_t at){
        return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at]))|
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+1]))<<8)|
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+2]))<<16)|
            (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+3]))<<24);
    };
    const auto count=u16(8);std::size_t cursor=10;
    std::unordered_map<WORD,MenuBitmap> result;result.reserve(count);
    for(std::uint16_t i=0;i<count;++i){
        if(cursor+10>bytes.size())throw std::runtime_error("The baked Anton text resource is truncated.");
        const auto id=u16(cursor);
        const auto width=u16(cursor+2);
        const auto height=u16(cursor+4);
        const auto size=u32(cursor+6);cursor+=10;
        const std::uint64_t expected=static_cast<std::uint64_t>(width)*height*4u;
        if(!width||!height||width>4096||height>4096||size!=expected||size>bytes.size()-cursor)
            throw std::runtime_error("The baked Anton text resource contains an invalid bitmap.");
        MenuBitmap bitmap;bitmap.width=width;bitmap.height=height;bitmap.pixelScale=2;
        bitmap.pixels.resize(static_cast<std::size_t>(width)*height);
        for(std::size_t pixel=0;pixel<bitmap.pixels.size();++pixel){
            const std::size_t at=cursor+pixel*4;
            const auto r=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at]));
            const auto g=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+1]));
            const auto b=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+2]));
            const auto a=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at+3]));
            bitmap.pixels[pixel]=(a<<24)|(r<<16)|(g<<8)|b;
        }
        if(!result.emplace(id,std::move(bitmap)).second)
            throw std::runtime_error("The baked Anton text resource repeats a bitmap id.");
        cursor+=size;
    }
    if(cursor!=bytes.size())throw std::runtime_error("The baked Anton text resource has trailing data.");
    return result;
}

std::uint32_t SampleColorKeyedBitmap(const MenuBitmap& source,
                                     magebros::vulkan::BitmapSample column,
                                     magebros::vulkan::BitmapSample row,
                                     std::uint32_t key) {
    const std::uint32_t fx[2]{256-column.fraction,column.fraction};
    const std::uint32_t fy[2]{256-row.fraction,row.fraction};
    const std::uint32_t xs[2]{column.first,column.second};
    const std::uint32_t ys[2]{row.first,row.second};
    std::uint64_t alphaSum=0,redSum=0,greenSum=0,blueSum=0;
    for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){
        const auto pixel=source.pixels[static_cast<std::size_t>(ys[y])*source.width+xs[x]];
        const auto alpha=(pixel&0x00ffffffu)==key?0u:(pixel>>24);
        const std::uint64_t weight=static_cast<std::uint64_t>(fx[x])*fy[y];
        const std::uint64_t weightedAlpha=weight*alpha;
        alphaSum+=weightedAlpha;
        redSum+=weightedAlpha*((pixel>>16)&0xffu);
        greenSum+=weightedAlpha*((pixel>>8)&0xffu);
        blueSum+=weightedAlpha*(pixel&0xffu);
    }
    if(!alphaSum)return 0;
    const auto channel=[alphaSum](std::uint64_t sum){
        return static_cast<std::uint32_t>((sum+alphaSum/2)/alphaSum);
    };
    const auto alpha=static_cast<std::uint32_t>((alphaSum+32768u)/65536u);
    return (alpha<<24)|(channel(redSum)<<16)|(channel(greenSum)<<8)|channel(blueSum);
}

std::optional<MenuBitmap> LoadUiFontBitmap(HINSTANCE instance,
                                           const std::filesystem::path& assetDirectory,
                                           WORD id,bool hdTextures){
    static std::array<std::optional<std::unordered_map<WORD,MenuBitmap>>,2> caches;
    auto& cached=caches[hdTextures?1:0];
    if(!cached)cached=[&] {
        auto decoded=DecodeUiFontAtlas(LoadRawResource(instance,assetDirectory,magebros::vulkan::kUiFontAtlasId));
        // Retained frames/icons come from imported bitmaps, never from our EXE.
        for(WORD resource:{537,560,561}) {
            auto& target=decoded.at(resource);
            const auto source=LoadBitmapFile(assetDirectory,resource,hdTextures);
            const auto key=source.pixels.front()&0x00ffffffu;
            std::vector<magebros::vulkan::BitmapSample> columns(target.width),rows(target.height);
            for(std::uint32_t x=0;x<target.width;++x)
                columns[x]=magebros::vulkan::BilinearBitmapSample(x,source.width,target.width);
            for(std::uint32_t y=0;y<target.height;++y)
                rows[y]=magebros::vulkan::BilinearBitmapSample(y,source.height,target.height);
            for(std::uint32_t y=0;y<target.height;++y)for(std::uint32_t x=0;x<target.width;++x) {
                const bool original=resource==537 ? !(x>=44&&x<=142&&y>=10&&y<=60) : x<80;
                if(!original)continue;
                target.pixels[static_cast<std::size_t>(y)*target.width+x]=
                    SampleColorKeyedBitmap(source,columns[x],rows[y],key);
            }
        }
        return decoded;
    }();
    const auto& bitmaps=*cached;
    const auto found=bitmaps.find(id);
    if(found==bitmaps.end())return std::nullopt;
    return found->second;
}

std::vector<std::uint32_t> ReadShaderFile(const std::filesystem::path& file,const char* fileName) {
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if(!input)throw std::runtime_error(std::string("Missing level shader: ")+fileName);
    const auto size=input.tellg();
    if(size<=0||size>1024*1024||static_cast<std::size_t>(size)%4)
        throw std::runtime_error("Invalid level shader size.");
    std::vector<std::uint32_t> words(static_cast<std::size_t>(size)/4);
    input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(words.data()),static_cast<std::streamsize>(size)))
        throw std::runtime_error("Cannot read level shader.");
    return words;
}

std::vector<std::uint32_t> LoadShader(const std::filesystem::path& assetDirectory,
                                      const char* fileName) {
    // Start already synchronized these with the running EXE. Old loose shaders
    // beside an earlier game binary must not shadow the current build.
#ifdef _WIN32
    return ReadShaderFile(assetDirectory / L"shaders" / std::filesystem::path(fileName), fileName);
#else
    return ReadShaderFile(ExecutableDirectory()/"linux-data/shaders"/fileName,fileName);
#endif
}

magebros::vulkan::SceneBitmap LoadSceneBitmap(HINSTANCE instance,
                                               const std::filesystem::path& assetDirectory,
                                               std::uint16_t resource,bool hdTextures=true) {
    if(resource==magebros::vulkan::kPauseAtlasId)
        return magebros::vulkan::DecodePauseAtlas(LoadRawResource(instance,assetDirectory,resource));
    auto b=LoadResourceBitmap(instance,assetDirectory,resource,hdTextures);
    if(resource==0x0a3){
        for(auto& pixel:b.pixels){
            const auto r=(pixel>>16)&0xffu,g=(pixel>>8)&0xffu,blue=pixel&0xffu;
            const auto luminance=(r*30u+g*59u+blue*11u)/100u;
            pixel=(255u-luminance)<<24;
        }
    }
    return {static_cast<std::uint32_t>(b.width),static_cast<std::uint32_t>(b.height),
            std::move(b.pixels),static_cast<std::uint32_t>((std::max)(1,b.pixelScale))};
}
magebros::vulkan::RenderModel LoadSceneModel(HINSTANCE instance,
                                              const std::filesystem::path& assetDirectory,
                                              std::uint16_t resource) {
    using namespace magebros::vulkan;
    Model source;RenderModel result;std::string error;
    if(!ParseTextModel(LoadRawResource(instance,assetDirectory,resource),source,error)||!BuildRenderModel(source,result,error))
        throw std::runtime_error("Model "+std::to_string(resource)+": "+error);
    return result;
}
magebros::vulkan::RenderModel LoadPlayerModelFile(const std::filesystem::path& file) {
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if(!input)throw std::runtime_error("Cannot open player model: "+file.u8string());
    const auto size=static_cast<std::streamoff>(input.tellg());
    if(size<=0||size>64*1024*1024)throw std::runtime_error("Invalid player model size: "+file.u8string());
    std::string bytes(static_cast<std::size_t>(size),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),size))throw std::runtime_error("Cannot read player model: "+file.u8string());
    magebros::vulkan::Model model;magebros::vulkan::RenderModel result;std::string error;
    if(!magebros::vulkan::ParseTextModel(bytes,model,error)||
       !magebros::vulkan::BuildRenderModel(model,result,error)||result.vertices.empty()||result.indices.empty())
        throw std::runtime_error("Player model "+file.u8string()+": "+error);
    return result;
}

magebros::vulkan::legacy::CollisionShape LoadCollisionShape(HINSTANCE instance,
                                                             const std::filesystem::path& assetDirectory,
                                                             WORD id){
    magebros::vulkan::Model model;std::string error;
    if(!magebros::vulkan::ParseTextModel(LoadRawResource(instance,assetDirectory,id),model,error))
        throw std::runtime_error("Collision model "+std::to_string(id)+": "+error);
    magebros::vulkan::legacy::CollisionShape result;
    result.vertices.reserve(model.positions.size());
    for(const auto& p:model.positions)result.vertices.push_back({p[0]*20.0f,p[2]*20.0f,-p[1]*20.0f});
    for(const auto& face:model.faces){if(face.positionIndices.size()<3)throw std::runtime_error("Invalid collision face");
        for(std::size_t i=1;i+1<face.positionIndices.size();++i){result.indices.push_back(face.positionIndices[0]);result.indices.push_back(face.positionIndices[i]);result.indices.push_back(face.positionIndices[i+1]);}}
    return result;
}


#ifdef _WIN32
int ScanCode(WPARAM key,LPARAM information) {
    (void)key;
    int scan=static_cast<int>((static_cast<unsigned long long>(information)>>16)&0xffu);
    if(scan==0)return -1;
    if(information&(1LL<<24))scan|=0x80;
    return scan;
}

LRESULT CALLBACK WindowProcedure(HWND window,UINT message,WPARAM w,LPARAM l) {
    auto* state=reinterpret_cast<WindowState*>(GetWindowLongPtrA(window,GWLP_USERDATA));
    if(message==WM_NCCREATE){
        const auto* info=reinterpret_cast<const CREATESTRUCTA*>(l);
        state=static_cast<WindowState*>(info->lpCreateParams);
        SetWindowLongPtrA(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(state));
    }
    if(message==WM_SYSKEYDOWN&&w==VK_F4)return DefWindowProcW(window,message,w,l);
    // Keep the configured window size/aspect ratio fixed. The launcher still
    // controls fullscreen mode; the title-bar maximize command is disabled.
    if(message==WM_SYSCOMMAND&&(w&0xfff0u)==SC_MAXIMIZE)return 0;
    if(message==WM_DISPLAYCHANGE&&state&&state->fullscreen){
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        if(GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor)){
            const auto& bounds=monitor.rcMonitor;
            SetWindowPos(window,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,
                         SWP_NOZORDER|SWP_NOACTIVATE);
        }
        return 0;
    }
    if(state&&state->app){
        if(message==WM_CHAR && state->mapNameInput){
            state->pendingNameInput.push_back(static_cast<wchar_t>(w));
            return 0;
        }
        if(message==WM_KEYDOWN||message==WM_SYSKEYDOWN||message==WM_KEYUP||message==WM_SYSKEYUP){
            if(state->levelActive){
                const bool down=message==WM_KEYDOWN||message==WM_SYSKEYDOWN;
                if(down&&(l&(1LL<<30)))return 0;
                if(state->pause.Paused()){
                    const int key=ScanCode(w,l);
                    if(key>=0)state->app->GetDInput()->SetKey(key,down);
                    return 0;
                }
                const int scan=ScanCode(w,l);
                bool mapped=false;
                if(scan>=0&&state->keyMapping)for(const auto& player:state->keyMapping->players)
                    for(const auto& action:player.actions)mapped=mapped||action.keyboardScan==scan;
                if(w=='R'&&down&&!mapped&&!state->pause.Leaving()&&!state->gameplay->ShopActive()){
                    state->restartLevel=true;return 0;
                }
                if(scan>=0&&state->gameplay)state->gameplay->SetKey(scan,down);
                return 0;
            }
            const int key=ScanCode(w,l);
            if(key>=0){state->app->GetDInput()->SetKey(key,message==WM_KEYDOWN||message==WM_SYSKEYDOWN);return 0;}
        }
        if(message==WM_ACTIVATEAPP){
            if(!w){
                state->app->GetDInput()->Clear();
                if(state->gameplay)state->gameplay->ClearInput();
                if(state->displayMode){ShowWindow(window,SW_MINIMIZE);state->displayMode->Restore();}
            }else if(state->displayMode&&!state->displayMode->Activate()){
                diagnostics::Write("Could not restore the selected fullscreen display mode.\r\n");
                ShowWindow(window,SW_MINIMIZE);
            }
            // MCISEQ implements pause as stop and does not support resume. Keep
            // the sequence running while minimized so its MIDI channel/program
            // state remains intact across window activation.
        }
        if(message==MM_MCINOTIFY && w==MCI_NOTIFY_SUCCESSFUL){
            state->app->GetMidiList()->Replay(static_cast<DWORD>(l));return 0;
        }
    }
    if(message==WM_CLOSE||message==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(window,message,w,l);
}


#else
void LinuxEvent(const SDL_Event& event,WindowState& state,bool& quit){
    if(event.type==SDL_QUIT || (event.type==SDL_WINDOWEVENT&&event.window.event==SDL_WINDOWEVENT_CLOSE)){quit=true;return;}
    if(event.type==SDL_WINDOWEVENT&&event.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
        state.app->GetDInput()->Clear();if(state.gameplay)state.gameplay->ClearInput();return;
    }
    if(state.mapNameInput){
        if(event.type==SDL_TEXTINPUT){try{state.pendingNameInput+=Wide(event.text.text);}catch(...){}}
        else if(event.type==SDL_KEYDOWN){
            const auto key=event.key.keysym.scancode;
            if(key==SDL_SCANCODE_RETURN||key==SDL_SCANCODE_KP_ENTER)state.pendingNameInput.push_back(13);
            else if(key==SDL_SCANCODE_BACKSPACE)state.pendingNameInput.push_back(8);
            else if(key==SDL_SCANCODE_ESCAPE)state.pendingNameInput.push_back(27);
        }
        return;
    }
    if(event.type!=SDL_KEYDOWN&&event.type!=SDL_KEYUP)return;
    const bool down=event.type==SDL_KEYDOWN;
    if(down&&event.key.repeat)return;
    const auto key=event.key.keysym.scancode;
    const int scan=LinuxScan(key);
    if(scan<0)return;
    if(state.levelActive&&!state.pause.Paused()){
        bool mapped=false;
        if(state.keyMapping)for(const auto& player:state.keyMapping->players)
            for(const auto& action:player.actions)mapped=mapped||action.keyboardScan==scan;
        if(key==SDL_SCANCODE_R&&down&&!mapped&&!state.pause.Leaving()&&!state.gameplay->ShopActive()){
            state.restartLevel=true;return;
        }
        if(state.gameplay)state.gameplay->SetKey(scan,down);
    }else state.app->GetDInput()->SetKey(scan,down);
}
#endif
} // namespace

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show) {
#else
int main(int argc,char** argv) {
    if(argc==3 && std::string(argv[1])=="--import-original"){
        const auto root=magebros::vulkan::ExecutableDirectory();
        std::string error;
        const bool ok=magebros::vulkan::ImportLinuxAssets(argv[2],root/"Extracted",error);
        if(!ok){
            std::ofstream out(root/"linux-import-error.txt");
            out<<error;
            std::fprintf(stderr,"Import failed: %s\n",error.c_str());
        }
        return ok?0:1;
    }
    HINSTANCE instance=nullptr;
    std::setlocale(LC_CTYPE,"");
#endif
    diagnostics::Session trace;
    try {
        using namespace magebros::vulkan;
#ifdef _WIN32
        SetProcessDPIAware();
#else
        LinuxSession linuxSession;
#endif
        const auto launcherDirectory = ExecutableDirectory();
        const auto assetDirectory = launcherDirectory / L"Extracted";
        std::filesystem::create_directories(launcherDirectory/L"Enhanced"/L"textures");
        std::filesystem::create_directories(EnhancedModelsPath(assetDirectory));
        const auto playerDirectory=EnhancedModelsPath(assetDirectory)/L"player";
        std::filesystem::create_directories(playerDirectory);
        PlayerCharacters characters(playerDirectory);
        const auto wandDirectory=EnhancedModelsPath(assetDirectory)/L"wands";
        std::filesystem::create_directories(wandDirectory);
        PlayerWands wands(wandDirectory);
        StartupSettings settings;
        diagnostics::Mark("startup.launcher.begin");
#ifdef _WIN32
        HMONITOR monitor=nullptr;
        if(!ShowStartupLauncher(instance,settings,monitor,assetDirectory)){
#else
        if(!ShowStartupLauncher(settings,assetDirectory)){
#endif
            diagnostics::Mark("startup.launcher.cancelled");
            return 0;
        }
        diagnostics::Mark("startup.launcher.ok");
        {
            char line[160]{};
            std::snprintf(line,sizeof(line),
                "settings %ux%u fullscreen %d vsync %d fxaa %d fps %d intro %d\r\n",
                settings.resolution.width,settings.resolution.height,settings.fullscreen?1:0,
                settings.vsync?1:0,settings.fxaa?1:0,settings.displayFps?1:0,settings.disableIntro?1:0);
            diagnostics::Write(line);
        }
        const bool disableIntro=settings.disableIntro;
        const bool displayFps=settings.displayFps;
        diagnostics::Mark("assets.valid");
        PrepareLocalSaves(launcherDirectory / L"save");
        WindowState state;
#ifdef _WIN32
        FullscreenDisplayMode displayMode(monitor,settings.resolution,settings.fullscreen);
        state.fullscreen=settings.fullscreen;
        state.displayMode=settings.fullscreen?&displayMode:nullptr;
        WNDCLASSW cls{};
        cls.lpfnWndProc=WindowProcedure;cls.hInstance=instance;
        cls.hCursor=LoadCursorA(nullptr,IDC_ARROW);
        cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(IDI_MAGEBROS));
        cls.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        cls.lpszClassName=L"MageBrosVulkan";
        if(!RegisterClassW(&cls))throw std::runtime_error("Cannot register the Vulkan menu window.");
        const DWORD style=settings.fullscreen?WS_POPUP:(WS_OVERLAPPEDWINDOW&~WS_MAXIMIZEBOX);
        const RECT bounds=GameWindowRectangle(monitor,settings,style);
        HWND window=CreateWindowExW(0,cls.lpszClassName,
            L"Mage Bros.",style,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,
            nullptr,nullptr,instance,&state);
        if(!window)throw std::runtime_error("Cannot create the Vulkan menu window.");
        WindowOwner owner{window};
#else
        state.fullscreen=settings.fullscreen;
        auto* sdlWindow=SDL_CreateWindow("Mage Bros.",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
            settings.resolution.width,settings.resolution.height,SDL_WINDOW_VULKAN|SDL_WINDOW_ALLOW_HIGHDPI|SDL_WINDOW_HIDDEN);
        if(!sdlWindow)throw std::runtime_error(SDL_GetError());
        HWND window=sdlWindow;WindowOwner owner{window};
        if(settings.fullscreen){
            SDL_DisplayMode wanted{};wanted.w=settings.resolution.width;wanted.h=settings.resolution.height;
            SDL_DisplayMode closest{};
            if(!SDL_GetClosestDisplayMode(SDL_GetWindowDisplayIndex(sdlWindow),&wanted,&closest)||
                closest.w!=wanted.w||closest.h!=wanted.h||
                SDL_SetWindowDisplayMode(sdlWindow,&closest)!=0||SDL_SetWindowFullscreen(sdlWindow,SDL_WINDOW_FULLSCREEN)!=0)
                throw std::runtime_error("Selected fullscreen mode is unavailable. Try a supported resolution or windowed mode.");
        }
#endif
        Renderer renderer;
        std::string error;
        RendererOptions options{settings.vsync,{}};
        options.fxaa=settings.fxaa;options.smaa=settings.smaa;
        options.smaaFragmentShader=LoadShader(assetDirectory,"smaa.frag.spv");
        options.ambientOcclusion=settings.ambientOcclusion;options.dynamicLights=settings.dynamicLights;options.dynamicShadows=settings.dynamicShadows;
        {
            options.fxaaVertexShader=LoadShader(assetDirectory,"fxaa.vert.spv");
            options.fxaaFragmentShader=LoadShader(assetDirectory,"fxaa.frag.spv");
        }
        if(!renderer.Initialize(instance,window,error,options))throw std::runtime_error(error);
        MenuSaveStore saves(FileSaveBackend(launcherDirectory / L"save"));
        XApplication app([instance,assetDirectory,&settings](WORD id){return LoadResourceBitmap(instance,assetDirectory,id,settings.hdTextures);},
                         window,instance,saves,disableIntro,assetDirectory);
        state.app=&app;
        MenuOptionsState menuOptions{};
        menuOptions.musicVolume=app.GetMusicVolume();
        menuOptions.fxaa=settings.fxaa;menuOptions.smaa=settings.smaa;
        menuOptions.ambientOcclusion=settings.ambientOcclusion;
        menuOptions.dynamicLights=settings.dynamicLights;menuOptions.dynamicShadows=settings.dynamicShadows;
        menuOptions.hdTextures=settings.hdTextures;
        app.SetMenuOptions(menuOptions);
        app.GetDInput()->SetKeyMapping(settings.keyMapping);
        state.keyMapping=&settings.keyMapping;
        state.fullscreen=settings.fullscreen;
        state.pause.hdTextures=settings.hdTextures;state.pause.dynamicShadows=settings.dynamicShadows;state.pause.dynamicLights=settings.dynamicLights;state.pause.smaa=settings.smaa;state.pause.fxaa=settings.fxaa;state.pause.ambientOcclusion=settings.ambientOcclusion;
        ApplicationBinding binding{state};
#ifdef _WIN32
        XInputReader controllers(true);
        DirectInputReader directControllers(window,true);
        app.FrameMove(1);
        ShowWindow(window,show);UpdateWindow(window);
#else
        app.FrameMove(1);
        SDL_FlushEvent(SDL_QUIT);
        SDL_ShowWindow(sdlWindow);
#endif
        auto last=Clock::now();
        FpsCounter fps;
        fps.Reset(last,renderer.PresentedFrames());
        std::unique_ptr<legacy::Runtime> gameplay;
        std::optional<EndingSequence> ending;
        GameplaySnapshots snapshots;
        std::vector<SceneDraw> actors;
        std::vector<legacy::DrawPart> hud;
        std::vector<std::uint32_t> levelVertex,levelFragment;
        LevelData activeLevel;
        std::optional<MapEditor> editor;
        std::unique_ptr<legacy::Runtime> editorPreview;
        std::vector<SceneDraw> editorDraws;
        int editorDrawRow=-1;std::uint32_t editorDrawWidth=0,editorDrawHeight=0;
        std::unordered_map<std::uint16_t,SceneBitmap> editorBitmapCache;
        std::unordered_map<std::uint16_t,RenderModel> editorModelCache;
        std::array<SceneBitmap,34> editorLabels{};
        std::filesystem::path editorFile;
        bool mapBrowser=false, editorBrowser=false, customPlaying=false;
        int editorPage=0, editorChoice=0; // NEW/EDIT, file list, name input
        std::wstring newMapName, nameError;
        std::vector<std::filesystem::path> customFiles;
        std::size_t customIndex=0;
        std::optional<LevelData> customToPlay;
        XLevelStatus campaignLevel{};
        auto characterLabels=PlayerCharacterLabels(characters);
        auto wandLabels=PlayerWandLabels(wands);
        auto pauseMenuLabels=PauseMenuLabels();
        const auto applySavedPlayerModels=[&](){
            const auto saved=app.GetModelChoices();
            std::array<std::wstring,2> bodies{{L"Standard1",L"Standard2"}};
            std::array<std::wstring,2> hands{{L"Standard",L"Standard"}};
            for(unsigned player=0;player<2;++player){
                try{if(!saved.bodies[player].empty())bodies[player]=ModelNameFromUtf8(saved.bodies[player]);}
                catch(const std::exception& failure){diagnostics::Write(failure.what());}
                try{if(!saved.hands[player].empty())hands[player]=ModelNameFromUtf8(saved.hands[player]);}
                catch(const std::exception& failure){diagnostics::Write(failure.what());}
            }
            characters.ResetSelections();
            if(!characters.SelectNames(bodies))characters.ResetSelections();
            wands.ResetSelections();
            if(!wands.SelectNames(hands))wands.ResetSelections();
            characterLabels=PlayerCharacterLabels(characters);
            wandLabels=PlayerWandLabels(wands);

            MenuModelChoices current{};
            for(unsigned player=0;player<2;++player){
                current.bodies[player]=ModelNameToUtf8(characters.Name(player));
                current.hands[player]=ModelNameToUtf8(wands.Name(player));
            }
            if(current.bodies!=saved.bodies||current.hands!=saved.hands)
                app.SetModelChoices(current);
        };
        std::string_view loggedPresentMode;
        bool menuDirty=true,hudDirty=true,logLevelRenderSize=false,firstLevelTick=false,bossMusicStopped=false;
        std::uint64_t menuRevision=0;
        // The original clears every level to black (XApplication::backgroundColor).
        constexpr std::uint32_t sceneBackground=0xff000000u;
        const SceneBitmapLoader loadBitmap=[instance,assetDirectory,&settings](std::uint16_t id){return LoadSceneBitmap(instance,assetDirectory,id,settings.hdTextures);};
        const SceneModelLoader loadModel=[instance,assetDirectory,&characters,&wands](std::uint16_t id){
            auto source=wands.Resolve(id);
            if(source.file.empty())source=characters.Resolve(source.resource);
            return source.file.empty()?LoadSceneModel(instance,assetDirectory,source.resource):LoadPlayerModelFile(source.file);
        };
        const auto mapDirectory=launcherDirectory/L"Enhanced"/L"maps";
        const auto loadEditorLabels=[&](){
            for(auto& bitmap:editorLabels)bitmap=SceneBitmap{2,2,std::vector<std::uint32_t>(4,0),1};
            std::vector<std::wstring> lines;
            if(editorBrowser){
                if(editorPage==0){
                    lines={L"MAP EDITOR",editorChoice==0?L"> NEW":L"  NEW",editorChoice==1?L"> EDIT":L"  EDIT",L"W S SELECT  Y CONFIRM",L"ESC BACK"};
                }else if(editorPage==1){
                    lines.push_back(L"EDIT MAP");
                    if(customFiles.empty())lines.push_back(L"NO SAVED MAPS");
                    else {
                        const std::size_t first=customIndex>2?customIndex-2:0;
                        const auto end=(std::min)(customFiles.size(),first+5);
                        for(std::size_t i=first;i<end;++i)
                            lines.push_back((i==customIndex?L"> ":L"  ")+DisplayPath(customFiles[i].stem()));
                    }
                    lines.push_back(L"W S SELECT  Y CONFIRM  ESC BACK");
                }else{
                    lines={L"NEW MAP",L"ENTER MAP NAME",newMapName.empty()?L"_":newMapName+L"_",L"ENTER CONFIRM  ESC BACK"};
                    if(!nameError.empty())lines.push_back(nameError);
                }
            }else if(mapBrowser){
                lines={L"CUSTOM MAPS",DisplayPath(customFiles[customIndex].stem()),L"LEFT RIGHT SELECT",L"FIRE PLAY  BACK EXIT"};
            }else if(editor->chooseWorld){
                lines={L"CHOOSE LEVEL TEXTURES",L"WORLD "+std::to_wstring(editor->map.world+1),L"Q E SELECT  Y CONFIRM",L"ESC EXIT"};
            }else if(editor->palette){
                lines={L"SELECT BLOCK OR OBJECT"};
                const auto& brushes=EditorBrushes();
                const int n=static_cast<int>(brushes.size());
                for(int d=-2;d<=2;++d){const int index=(editor->selected+d+n)%n;
                    const std::string name=brushes[static_cast<std::size_t>(index)].name;
                    lines.push_back((d==0?L"> ":L"  ")+std::wstring(name.begin(),name.end()));}
                lines.push_back(L"W S SELECT  Y CONFIRM  TAB BACK");
            }else{
                const std::string name=EditorBrushes()[static_cast<std::size_t>(editor->selected)].name;
                lines={L"MAP EDITOR",std::wstring(name.begin(),name.end()),L"WASD MOVE  Q E SELECT  Y PLACE",L"U DELETE  PLUS MINUS HEIGHT",L"TAB LIST  F5 SAVE  ESC EXIT"};
            }
            for(std::size_t i=0;i<lines.size();++i){
                const bool objectLabel=!editorBrowser&&!mapBrowser&&!editor->chooseWorld&&
                    (editor->palette?(i>=1&&i<=5):(i==1));
                editorLabels[i]=PlayerCharacterLabel(lines[i],true,objectLabel?std::wstring::npos:0);
            }
        };
        const auto rebuildEditor=[&](){
            if(!editor)return;
            if(levelVertex.empty()){levelVertex=LoadShader(assetDirectory,"level.vert.spv");levelFragment=LoadShader(assetDirectory,"level.frag.spv");}
            loadEditorLabels();SceneData scene;
            const SceneBitmapLoader cachedBitmap=[&](std::uint16_t id){
                auto it=editorBitmapCache.find(id);if(it==editorBitmapCache.end())it=editorBitmapCache.emplace(id,loadBitmap(id)).first;return it->second;};
            const SceneModelLoader cachedModel=[&](std::uint16_t id){
                auto it=editorModelCache.find(id);if(it==editorModelCache.end())it=editorModelCache.emplace(id,loadModel(id)).first;return it->second;};
            if(!BuildLevelScene(editor->map,true,cachedBitmap,cachedModel,scene,error,&characterLabels,&wandLabels,&editorLabels))throw std::runtime_error(error);
            std::array<legacy::XHeroStatus,2> status{};
            auto preview=std::make_unique<legacy::Runtime>(editor->map,true,status,
                [instance,assetDirectory](WORD id){return LoadCollisionShape(instance,assetDirectory,id);},scene.bitmapSizes);
            if(!renderer.SetLevel(std::move(scene),levelVertex,levelFragment,error))throw std::runtime_error(error);
            editorPreview=std::move(preview);
            editorDraws.clear();editorDrawRow=-1;
        };
        const auto closeEditor=[&](){
            editor.reset();editorPreview.reset();editorDraws.clear();editorBitmapCache.clear();editorModelCache.clear();mapBrowser=false;editorBrowser=false;state.mapNameInput=false;state.pendingNameInput.clear();customFiles.clear();editorFile.clear();
            app.GetDInput()->Clear();if(!renderer.Use2D(error))throw std::runtime_error(error);
            app.SetState(XApplication::START_TITLE);app.FrameMove(1);menuDirty=true;last=Clock::now();
        };
        const auto startLevel=[&](){
            state.musicVolume=app.GetMusicVolume();
            applySavedPlayerModels();
            bossMusicStopped=false;
            diagnostics::Mark("level.load.begin");
            const auto& hero=app.GetHeroStatus(1);
            const int world=app.GetLevelStatus().currentWorld,stage=app.GetLevelStatus().currentLevel;
            char snapshot[192]{};
            std::snprintf(snapshot,sizeof(snapshot),"level %d-%02d; players %d; magic %d; wand %d; gold %d\r\n",
                world+1,stage+1,app.singlePlayer?1:2,
                static_cast<int>(hero.magicLevel),static_cast<int>(hero.wandType),static_cast<int>(hero.gold));
            diagnostics::Write(snapshot);
            if(levelVertex.empty()){
                levelVertex=LoadShader(assetDirectory,"level.vert.spv");
                levelFragment=LoadShader(assetDirectory,"level.frag.spv");
            }
            LevelData level;
            const WORD id=LevelResourceId(world,stage);
            if(!id)throw std::runtime_error("Invalid selected level.");
            diagnostics::Mark("level.parse.begin");
            if(customToPlay){level=std::move(*customToPlay);customToPlay.reset();}
            else if(!ParseLevel(LoadRawResource(instance,assetDirectory,id),world,stage,level,error))throw std::runtime_error(error);
            diagnostics::Mark("level.parse.ok");
            SceneData scene;
            if(!BuildLevelScene(level,app.singlePlayer,loadBitmap,loadModel,scene,error,
                                &characterLabels,&wandLabels,&pauseMenuLabels))throw std::runtime_error(error);
            activeLevel=level;
            diagnostics::Mark("level.scene.ok");
            std::array<legacy::XHeroStatus,2> status{};
            for(int i=0;i<2;++i)CopyHeroProgress(status[i],app.GetHeroStatus(i==0));
            diagnostics::Mark("level.runtime.begin");
            auto next=std::make_unique<legacy::Runtime>(std::move(level),app.singlePlayer,status,
                [instance,assetDirectory](WORD id){return LoadCollisionShape(instance,assetDirectory,id);},scene.bitmapSizes);
            next->SetKeyMapping(settings.keyMapping);
            diagnostics::Mark("level.runtime.ok");
            if(!renderer.SetLevel(std::move(scene),levelVertex,levelFragment,error))throw std::runtime_error(error);
            diagnostics::Mark("level.renderer.ok");
            gameplay=std::move(next);state.gameplay=gameplay.get();state.levelActive=true;
            state.restartLevel=false;state.transition={};state.pause={};
            state.pause.hdTextures=settings.hdTextures;state.pause.dynamicShadows=settings.dynamicShadows;state.pause.dynamicLights=settings.dynamicLights;state.pause.smaa=settings.smaa;state.pause.fxaa=settings.fxaa;state.pause.ambientOcclusion=settings.ambientOcclusion;
            app.GetDInput()->Clear();
            snapshots.Reset(*gameplay);
            hudDirty=true;logLevelRenderSize=true;firstLevelTick=true;
            app.GetMidiList()->Play(magebros::vulkan::MusicForLevel(activeLevel));
            diagnostics::Mark("level.active");
            last=Clock::now();
        };
#ifdef _WIN32
        MSG message{};
        while(message.message!=WM_QUIT){
            if(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
                TranslateMessage(&message);DispatchMessageW(&message);continue;
            }
            if(IsIconic(window)){
                WaitMessage();last=Clock::now();fps.Reset(last,renderer.PresentedFrames());continue;
            }
#else
        bool quit=false,textInput=false;
        while(!quit){
            if(textInput!=state.mapNameInput){
                textInput=state.mapNameInput;
                if(textInput)SDL_StartTextInput();else SDL_StopTextInput();
            }
            SDL_Event event{};
            while(SDL_PollEvent(&event)){
                if(event.type==SDL_WINDOWEVENT&&event.window.windowID!=SDL_GetWindowID(sdlWindow))continue;
                LinuxEvent(event,state,quit);
            }
            if(quit)break;
            if(SDL_GetWindowFlags(sdlWindow)&SDL_WINDOW_MINIMIZED){
                WaitMessage();last=Clock::now();fps.Reset(last,renderer.PresentedFrames());continue;
            }
#endif
            const auto now=Clock::now();
            if(state.levelActive&&gameplay){RECT size{};if(GetClientRect(window,&size))
                gameplay->SetViewport(static_cast<std::uint32_t>((std::max)(LONG{0},size.right-size.left)),
                                      static_cast<std::uint32_t>((std::max)(LONG{0},size.bottom-size.top)));}
            if((displayFps||editor)&&fps.Sample(now,renderer.PresentedFrames()))menuDirty=hudDirty=true;
            auto ticks=(now-last)/kGameTick;
            if(ticks>0){
                if(ticks>10){ticks=10;last=now;} else last+=kGameTick*ticks;
#ifdef _WIN32
                const auto gamepads=MergeControllers(controllers.Read(now),directControllers.Read());
#else
                const auto gamepads=(SDL_GetWindowFlags(sdlWindow)&SDL_WINDOW_INPUT_FOCUS)?ReadLinuxControllers():std::array<GamepadState,8>{};
#endif
                const auto playerGamepads=AssignPlayers(gamepads,settings.keyMapping);
                if(state.levelActive&&gameplay&&!state.pause.Paused()){
                    for(int player=0;player<2;++player)
                        gameplay->SetGamepadState(player,playerGamepads[static_cast<std::size_t>(player)]);
                    gameplay->BeginFrame();
                    using magebros::vulkan::GameAction;
                    const bool backPressed=gameplay->GetActionPressed(0,GameAction::Back)||
                                           gameplay->GetActionPressed(1,GameAction::Back);
                    if(backPressed)OpenLevelPause(state);
                }
                if(state.levelActive&&state.pause.Paused()){
                    auto* input=app.GetDInput();
                    input->SetGamepadStates(gamepads);
                    input->UpdateInputState();
                    using magebros::vulkan::GameAction;
                    const auto pressed=[&](GameAction action){return input->GetActionPressed(0,action)||input->GetActionPressed(1,action);};
                    const auto command=state.pause.Update(pressed(GameAction::Back),
                        pressed(GameAction::Up),pressed(GameAction::Down),
                        pressed(GameAction::Left),pressed(GameAction::Right),
                        pressed(GameAction::Fire)||pressed(GameAction::Jump)||pressed(GameAction::Start),
                        state.musicVolume);
                    if(command==PauseCommand::Move||command==PauseCommand::VolumeChanged)
                        app.GetSoundList()->PlayMono(0xec,1.0f,0);
                    if(command==PauseCommand::VolumeChanged)
                        app.SetMusicVolume(state.musicVolume);
                    if(command==PauseCommand::ToggleFxaa||command==PauseCommand::ToggleAo||command==PauseCommand::ToggleLights||command==PauseCommand::ToggleShadows){
                        const bool cycle=command==PauseCommand::ToggleFxaa;
                        const bool left=pressed(GameAction::Left);
                        const int current=settings.fxaa?0:settings.smaa?1:2;
                        const int next=cycle?(current+(left?2:1))%3:current;
                        const bool fxaa=next==0,smaa=next==1;
                        const bool ao=command==PauseCommand::ToggleAo?!settings.ambientOcclusion:settings.ambientOcclusion;
                        const bool lights=command==PauseCommand::ToggleLights?!settings.dynamicLights:settings.dynamicLights;
                        const bool shadows=command==PauseCommand::ToggleShadows?!settings.dynamicShadows:settings.dynamicShadows;
                        if(!renderer.SetPostProcessing(fxaa,smaa,ao,lights,shadows,error))throw std::runtime_error(error);
                        settings.dynamicShadows=shadows;state.pause.dynamicShadows=shadows;settings.dynamicLights=lights;state.pause.dynamicLights=lights;
                        settings.fxaa=fxaa;settings.smaa=smaa;settings.ambientOcclusion=ao;
                        state.pause.fxaa=fxaa;state.pause.smaa=smaa;state.pause.ambientOcclusion=ao;
                        auto menuOptions=app.GetMenuOptions();
                        menuOptions.fxaa=fxaa;menuOptions.smaa=smaa;menuOptions.ambientOcclusion=ao;
                        menuOptions.dynamicLights=lights;menuOptions.dynamicShadows=shadows;
                        app.SetMenuOptions(menuOptions);
                        if(!SaveRuntimeSettings(settings))diagnostics::Write("Could not save graphics settings.\r\n");
                        app.GetSoundList()->PlayMono(0xec,1.0f,0);
                    }
                    if(command==PauseCommand::ToggleHdTextures){
                        const bool previous=settings.hdTextures;
                        settings.hdTextures=!previous;
                        SceneData scene;
                        bool ready=false;
                        try{
                            if(!BuildLevelScene(activeLevel,app.singlePlayer,loadBitmap,loadModel,scene,error,
                                                &characterLabels,&wandLabels,&pauseMenuLabels))
                                throw std::runtime_error(error);
                            app.GetSurfaceList()->Reload();
                            ready=true;
                        }catch(const std::exception& failure){
                            settings.hdTextures=previous;
                            diagnostics::Write(failure.what());
                            MessageBoxA(window,failure.what(),"Mage Bros. - HD textures",MB_OK|MB_ICONERROR);
                        }
                        if(ready){
                            auto bitmapSizes=scene.bitmapSizes;
                            if(!renderer.SetLevel(std::move(scene),levelVertex,levelFragment,error))throw std::runtime_error(error);
                            gameplay->SetBitmapSizes(std::move(bitmapSizes));
                            state.pause.hdTextures=settings.hdTextures;
                            auto menuOptions=app.GetMenuOptions();menuOptions.hdTextures=settings.hdTextures;
                            app.SetMenuOptions(menuOptions);
                            if(!SaveRuntimeSettings(settings))diagnostics::Write("Could not save HD texture setting.\r\n");
                            hudDirty=true;menuDirty=true;
                            app.GetSoundList()->PlayMono(0xec,1.0f,0);
                        }
                        last=Clock::now();
                    }
                    const bool changingCharacter=command==PauseCommand::PreviousCharacter||command==PauseCommand::NextCharacter;
                    const bool changingWand=command==PauseCommand::PreviousWand||command==PauseCommand::NextWand;
                    if(changingCharacter||changingWand){
                        const auto player=static_cast<unsigned>(changingCharacter?state.pause.CharacterPlayer():state.pause.WandPlayer());
                        PlayerModelCatalog& catalog=changingCharacter?static_cast<PlayerModelCatalog&>(characters):static_cast<PlayerModelCatalog&>(wands);
                        const auto old=catalog.Selection(player);
                        const bool forward=command==PauseCommand::NextCharacter||command==PauseCommand::NextWand;
                        if(catalog.Cycle(player,forward?1:-1)){
                            SceneData scene;
                            std::array<SceneBitmap,4> nextLabels;
                            bool ready=false;
                            try{
                                // Validate every pose, including Player2's choice in a single-player game.
                                if(changingWand){
                                    for(unsigned pose=0;pose<kPlayerWandFiles.size();++pose)loadModel(PlayerWandResource(player,pose));
                                    nextLabels=PlayerWandLabels(wands);
                                }else{
                                    for(unsigned pose=0;pose<5;++pose)loadModel(static_cast<std::uint16_t>((player==0?355:360)+pose));
                                    nextLabels=PlayerCharacterLabels(characters);
                                }
                                const auto* bodies=changingCharacter?&nextLabels:&characterLabels;
                                const auto* hands=changingWand?&nextLabels:&wandLabels;
                                if(!BuildLevelScene(activeLevel,app.singlePlayer,loadBitmap,loadModel,scene,error,
                                                    bodies,hands,&pauseMenuLabels))
                                    throw std::runtime_error(error);
                                ready=true;
                            }catch(const std::exception& failure){
                                diagnostics::Write(failure.what());
                                const auto message=std::wstring(changingWand?L"Cannot load hands \"":L"Cannot load character \"")+catalog.Name(player)+
                                    L"\". Check all model files in this folder.\nUse text DirectX .x models compatible with the game.";
                                catalog.Select(player,old);
                                MessageBoxW(window,message.c_str(),L"Mage Bros. - player model",MB_OK|MB_ICONERROR);
                            }
                            if(ready){
                                if(!renderer.SetLevel(std::move(scene),levelVertex,levelFragment,error))throw std::runtime_error(error);
                                if(changingCharacter)characterLabels=std::move(nextLabels);
                                else wandLabels=std::move(nextLabels);
                                auto choices=app.GetModelChoices();
                                if(changingCharacter)choices.bodies[player]=ModelNameToUtf8(catalog.Name(player));
                                else choices.hands[player]=ModelNameToUtf8(catalog.Name(player));
                                if(!app.SetModelChoices(choices))
                                    diagnostics::Write("Could not save selected player models.\r\n");
                                app.GetSoundList()->PlayMono(0xec,1.0f,0);
                                hudDirty=true;
                            }
                            last=Clock::now();
                        }
                    }
                    if(command==PauseCommand::Resume||command==PauseCommand::Leave){
                        ClearLevelControls(state);
                        app.GetSoundList()->PlayMono(0xed,1.0f,0);
                        if(command==PauseCommand::Leave){
                            diagnostics::Mark("pause.leave.death.begin");
                            diagnostics::HeroStatus(gameplay->Status(0));
                            gameplay->TriggerEscapeDeath();
                            app.GetMidiList()->Stop();
                        }else{
                            diagnostics::Mark("pause.resume");
                        }
                        snapshots.Reset(*gameplay);
                        hudDirty=true;
                        last=now;
                    }
                }else if(state.levelActive){
                    bool advanced=false;
                    for(decltype(ticks) i=0;i<ticks;++i){
                        if(state.transition.Simulating()){
                            if(i+1==ticks)snapshots.BeforeLastTick(*gameplay,!advanced);
                            gameplay->Tick();
                            advanced=true;
                        }
                        const auto before=state.transition.Outcome();
                        const bool completed=gameplay->Completed();
                        state.transition.Advance(completed&&!state.pause.Leaving(),
                                                 gameplay->Failed()||(completed&&state.pause.Leaving()));
                        if(before==LevelOutcome::Playing&&state.transition.Outcome()==LevelOutcome::Lost)
                            diagnostics::Mark("death.animation.finished");
                    }
                    if(advanced){
                        if(gameplay->TakeMusicStopRequest()){app.GetMidiList()->Stop();bossMusicStopped=true;}
                        if(firstLevelTick){diagnostics::Mark("level.first.tick");firstLevelTick=false;}
                        for(const auto& sound:gameplay->TakeSoundEvents())
                            app.GetSoundList()->PlayStereo(sound.id,sound.pan,1.0f,0);
                        snapshots.AfterTicks(*gameplay);
                        hudDirty=true;
                    }
                }else{
                    auto* input=app.GetDInput();
                    input->SetGamepadStates(gamepads);
                    if(editor){
                        input->UpdateInputState();
                        using magebros::vulkan::GameAction;
                        const auto pressed=[&](GameAction a){return input->GetActionPressed(0,a)||input->GetActionPressed(1,a);};
                        bool rebuild=false;
                        const MapEditor beforeEdit=*editor;
                        const std::size_t beforeIndex=customIndex;
                        if(editorBrowser){
                            const bool back=input->GetPhysicalKeyboardPressed(0x01);
                            const bool up=input->GetPhysicalKeyboardPressed(0x11)||input->GetPhysicalKeyboardPressed(0x10)||input->GetPhysicalKeyboardPressed(0x1e);
                            const bool down=input->GetPhysicalKeyboardPressed(0x1f)||input->GetPhysicalKeyboardPressed(0x12)||input->GetPhysicalKeyboardPressed(0x20);
                            const bool confirm=input->GetPhysicalKeyboardPressed(0x15)||input->GetPhysicalKeyboardPressed(0x1c);
                            if(editorPage==0){
                                if(back)closeEditor();
                                else if(up||down){editorChoice=1-editorChoice;rebuild=true;}
                                else if(confirm){
                                    if(editorChoice==0){editorPage=2;newMapName.clear();nameError.clear();state.pendingNameInput.clear();state.mapNameInput=true;}
                                    else{editorPage=1;customIndex=0;}
                                    input->Clear();rebuild=true;
                                }
                            }else if(editorPage==1){
                                if(back){editorPage=0;rebuild=true;}
                                else if(!customFiles.empty()&&(up||down)){
                                    customIndex=(customIndex+(down?1:customFiles.size()-1))%customFiles.size();rebuild=true;
                                }else if(!customFiles.empty()&&confirm){
                                    editorFile=customFiles[customIndex];*editor=MapEditor(LoadCustomMap(editorFile));editorBrowser=false;rebuild=true;
                                }
                            }else{
                                auto chars=std::move(state.pendingNameInput);state.pendingNameInput.clear();
                                for(wchar_t ch:chars){
                                    if(ch==27){editorPage=0;state.mapNameInput=false;newMapName.clear();nameError.clear();rebuild=true;break;}
                                    if(ch==8){if(!newMapName.empty())newMapName.pop_back();nameError.clear();rebuild=true;continue;}
                                    if(ch==13){
                                        try{
                                            if(newMapName.empty()||newMapName.back()==L' '||newMapName.back()==L'.')throw std::runtime_error("ENTER A VALID NAME");
                                            std::filesystem::create_directories(mapDirectory);
                                            const auto target=mapDirectory/NamedPath(L"W1_"+newMapName+L".txt");
#ifdef _WIN32
                                            HANDLE reserved=CreateFileW(target.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                                            if(reserved==INVALID_HANDLE_VALUE)throw std::runtime_error("NAME EXISTS OR CANNOT SAVE");
                                            CloseHandle(reserved);
#else
                                            ReserveMapFile(target);
#endif
                                            MapEditor fresh;
                                            try{SaveCustomMap(target,fresh.map);}catch(...){std::error_code ec;std::filesystem::remove(target,ec);throw;}
                                            editorFile=target;*editor=std::move(fresh);editorBrowser=false;state.mapNameInput=false;input->Clear();rebuild=true;
                                        }catch(const std::exception& ex){const std::string text=ex.what();nameError.assign(text.begin(),text.end());rebuild=true;}
                                        break;
                                    }
                                    if(ch>=32 && ch!=127 && newMapName.size()<48 && std::wstring(L"<>:\"/\\|?*").find(ch)==std::wstring::npos){newMapName.push_back(ch);nameError.clear();rebuild=true;}
                                    else if(ch>=32){nameError=L"INVALID CHARACTER OR NAME TOO LONG";rebuild=true;}
                                }
                            }
                        }else if(mapBrowser){
                            if(pressed(GameAction::Back)){closeEditor();}
                            else if(pressed(GameAction::Left)||pressed(GameAction::Right)||pressed(GameAction::Up)||pressed(GameAction::Down)){
                                const bool forward=pressed(GameAction::Right)||pressed(GameAction::Down);
                                customIndex=(customIndex+(forward?1:customFiles.size()-1))%customFiles.size();
                                *editor=MapEditor(LoadCustomMap(customFiles[customIndex]));rebuild=true;
                            }else if(pressed(GameAction::Fire)||pressed(GameAction::Start)){
                                campaignLevel=app.GetLevelStatus();customPlaying=true;
                                app.GetLevelStatus().currentWorld=static_cast<signed char>(editor->map.world);
                                app.GetLevelStatus().currentLevel=0;
                                customToPlay=editor->map;editor.reset();editorPreview.reset();editorDraws.clear();editorBitmapCache.clear();editorModelCache.clear();mapBrowser=false;
                                app.GetDInput()->Clear();startLevel();
                            }
                        }else if(editor->chooseWorld){
                            if(input->GetPhysicalKeyboardPressed(0x01))closeEditor();
                            else if(input->GetPhysicalKeyboardPressed(0x10)||input->GetPhysicalKeyboardPressed(0x1e)||input->GetPhysicalKeyboardPressed(0x11)){editor->World(-1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x12)||input->GetPhysicalKeyboardPressed(0x20)||input->GetPhysicalKeyboardPressed(0x1f)){editor->World(1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x15)||input->GetPhysicalKeyboardPressed(0x1c)){
                                try{
                                    if(!editorFile.empty()&&CustomMapWorld(editorFile)!=editor->map.world){
                                        auto name=DisplayPath(editorFile.filename());name[1]=static_cast<wchar_t>(L'1'+editor->map.world);
                                        const auto target=editorFile.parent_path()/NamedPath(name);
                                        if(std::filesystem::exists(target))throw std::runtime_error("A map with this name already exists for that world.");
                                        std::filesystem::rename(editorFile,target);editorFile=target;
                                    }
                                    editor->chooseWorld=false;rebuild=true;
                                }catch(const std::exception& ex){MessageBoxA(window,ex.what(),"Map editor",MB_OK|MB_ICONERROR);}
                            }
                        }else if(editor->palette){
                            if(input->GetPhysicalKeyboardPressed(0x01)||input->GetPhysicalKeyboardPressed(0x0f)){editor->palette=false;rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x11)||input->GetPhysicalKeyboardPressed(0x10)){editor->Select(-1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x1f)||input->GetPhysicalKeyboardPressed(0x12)){editor->Select(1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x1e)){editor->Select(-10);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x20)){editor->Select(10);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x15)||input->GetPhysicalKeyboardPressed(0x1c)){editor->palette=false;rebuild=true;}
                        }else{
                            if(input->GetPhysicalKeyboardPressed(0x01)){
                                if(!editor->dirty||MessageBoxW(window,L"Leave without saving changes?",L"Map editor",MB_YESNO|MB_ICONQUESTION)==IDYES)closeEditor();
                            }else if(input->GetPhysicalKeyboardPressed(0x0f)){editor->palette=true;rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x15)){editor->Paint();rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x16)){editor->Erase();rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x0d)||input->GetPhysicalKeyboardPressed(0x4e)){editor->AdjustHeight(1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x0c)||input->GetPhysicalKeyboardPressed(0x4a)){editor->AdjustHeight(-1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x10)){editor->Select(-1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x12)){editor->Select(1);rebuild=true;}
                            else if(input->GetPhysicalKeyboardPressed(0x3f)){
                                try{
                                    std::filesystem::create_directories(mapDirectory);
                                    if(editorFile.empty()){
                                        for(unsigned number=1;number<10000;++number){
                                            const auto name=L"W"+std::to_wstring(editor->map.world+1)+L"_map"+std::to_wstring(number)+L".txt";
                                            const auto path=mapDirectory/name;
                                            if(!std::filesystem::exists(path)){editorFile=path;break;}
                                        }
                                        if(editorFile.empty())throw std::runtime_error("Cannot allocate map filename.");
                                    }
                                    SaveCustomMap(editorFile,editor->map);editor->dirty=false;
                                    const auto message=L"Saved: "+DisplayPath(editorFile.filename());
                                    MessageBoxW(window,message.c_str(),L"Map editor",MB_OK|MB_ICONINFORMATION);
                                }catch(const std::exception& ex){MessageBoxA(window,ex.what(),"Map editor",MB_OK|MB_ICONERROR);}
                                input->Clear();last=Clock::now();
                            }else if(input->GetPhysicalKeyboardPressed(0x1e))editor->Move(0,-1);
                            else if(input->GetPhysicalKeyboardPressed(0x20))editor->Move(0,1);
                            else if(input->GetPhysicalKeyboardPressed(0x11))editor->Move(-1,0);
                            else if(input->GetPhysicalKeyboardPressed(0x1f))editor->Move(1,0);
                        }
                        if(rebuild&&editor){
                            try{rebuildEditor();}
                            catch(const std::exception& ex){
                                diagnostics::Write(ex.what());MessageBoxA(window,ex.what(),"Map editor",MB_OK|MB_ICONERROR);
                                *editor=beforeEdit;customIndex=beforeIndex;rebuildEditor();
                            }
                        }
                    }else if(ending){
                        input->UpdateInputState();
                        if(ending->Advance(static_cast<int>(ticks),CheckButtonPressed(input)||
                            input->GetActionPressed(0,magebros::vulkan::GameAction::Back)||
                            input->GetActionPressed(1,magebros::vulkan::GameAction::Back)))
                            app.GetSoundList()->PlayMono(0xed,1.0f,0);
                    }else{
                        app.FrameMove(static_cast<DWORD>(ticks));
                        menuDirty=true;
                    }
                }
            }
            if(!state.levelActive&&!ending&&app.ConsumeMenuOptionsChanged()){
                const auto requested=app.GetMenuOptions();
                const auto previous=settings;
                try{
                    if(!renderer.SetPostProcessing(requested.fxaa,requested.smaa,requested.ambientOcclusion,
                                                   requested.dynamicLights,requested.dynamicShadows,error))
                        throw std::runtime_error(error);
                    if(requested.hdTextures!=previous.hdTextures){
                        settings.hdTextures=requested.hdTextures;
                        app.GetSurfaceList()->Reload();
                    }
                    settings.fxaa=requested.fxaa;settings.smaa=requested.smaa;
                    settings.ambientOcclusion=requested.ambientOcclusion;
                    settings.dynamicLights=requested.dynamicLights;settings.dynamicShadows=requested.dynamicShadows;
                    state.pause.fxaa=requested.fxaa;state.pause.smaa=requested.smaa;
                    state.pause.ambientOcclusion=requested.ambientOcclusion;
                    state.pause.dynamicLights=requested.dynamicLights;state.pause.dynamicShadows=requested.dynamicShadows;
                    state.pause.hdTextures=requested.hdTextures;
                    if(!SaveRuntimeSettings(settings))diagnostics::Write("Could not save main menu graphics settings.\r\n");
                }catch(const std::exception& failure){
                    settings=previous;
                    auto rollback=requested;
                    rollback.fxaa=previous.fxaa;rollback.smaa=previous.smaa;
                    rollback.ambientOcclusion=previous.ambientOcclusion;
                    rollback.dynamicLights=previous.dynamicLights;rollback.dynamicShadows=previous.dynamicShadows;
                    rollback.hdTextures=previous.hdTextures;
                    app.SetMenuOptions(rollback);
                    std::string rollbackError;
                    if(!renderer.SetPostProcessing(previous.fxaa,previous.smaa,previous.ambientOcclusion,
                                                   previous.dynamicLights,previous.dynamicShadows,rollbackError))
                        diagnostics::Write(rollbackError.c_str());
                    diagnostics::Write(failure.what());
                    MessageBoxA(window,failure.what(),"Mage Bros. - Options",MB_OK|MB_ICONERROR);
                }
                menuDirty=true;
            }
            if(const auto saveError=saves.TakeError();!saveError.empty()){
                MessageBoxA(window,saveError.c_str(),"Mage Bros - save error",MB_OK|MB_ICONERROR);
                last=Clock::now();
            }
            if(app.IsExitRequested()){
#ifdef _WIN32
                PostQuitMessage(0);continue;
#else
                break;
#endif
            }
            if(app.ConsumeMapEditorRequest()){
                editor.emplace();editorFile.clear();mapBrowser=false;editorBrowser=true;editorPage=0;editorChoice=0;state.mapNameInput=false;state.pendingNameInput.clear();customFiles.clear();customIndex=0;app.GetDInput()->Clear();
                {std::error_code ec;std::filesystem::create_directories(mapDirectory,ec);
                 for(std::filesystem::directory_iterator it(mapDirectory,ec),end;!ec&&it!=end;it.increment(ec)){
                    if(it->is_regular_file(ec)&&CustomMapWorld(it->path())>=0&&it->path().extension()==L".txt"){
                        try{(void)LoadCustomMap(it->path());customFiles.push_back(it->path());}catch(const std::exception& ex){diagnostics::Write(ex.what());}
                    }
                 }std::sort(customFiles.begin(),customFiles.end());}
                try{rebuildEditor();}catch(const std::exception& ex){MessageBoxA(window,ex.what(),"Map editor",MB_OK|MB_ICONERROR);closeEditor();}
                last=Clock::now();continue;
            }
            if(app.ConsumeCustomMapsRequest()){
                customFiles.clear();std::error_code ec;
                std::filesystem::create_directories(mapDirectory,ec);
                for(std::filesystem::directory_iterator it(mapDirectory,ec),end;!ec&&it!=end;it.increment(ec)){
                    if(it->is_regular_file(ec)&&CustomMapWorld(it->path())>=0&&it->path().extension()==L".txt"){
                        try{(void)LoadCustomMap(it->path());customFiles.push_back(it->path());}
                        catch(const std::exception& ex){diagnostics::Write(ex.what());}
                    }
                }
                std::sort(customFiles.begin(),customFiles.end());
                if(customFiles.empty())MessageBoxW(window,L"No custom maps found in Enhanced\\maps.",L"Custom maps",MB_OK|MB_ICONINFORMATION);
                else {try{customIndex=0;editor.emplace(LoadCustomMap(customFiles[0]));mapBrowser=true;app.GetDInput()->Clear();rebuildEditor();}
                    catch(const std::exception& ex){editor.reset();mapBrowser=false;MessageBoxA(window,ex.what(),"Custom maps",MB_OK|MB_ICONERROR);}}
                last=Clock::now();continue;
            }
            if(app.ConsumeStartGameRequest()){
                startLevel();continue;
            }
            if(state.levelActive&&state.transition.Ready()){
                auto& level=app.GetLevelStatus();
                const auto outcome=state.transition.Outcome();
                const auto destination=customPlaying?LevelDestination::Map:DestinationAfterLevel(outcome,level.currentWorld,level.currentLevel);
                if(outcome==LevelOutcome::Cleared&&!customPlaying){
                    if(destination==LevelDestination::NextLevel)level.IncreaseLevel();
                    else level.IncreaseWorld();
                }
                if(destination==LevelDestination::Map){
                    diagnostics::Mark("menu.return.renderer.begin");
                    if(!renderer.Use2D(error))throw std::runtime_error(error);
                    diagnostics::Mark("menu.return.save.begin");
                }
                if(!customPlaying)CommitGameplayProgress(app,*gameplay);
                if(destination==LevelDestination::NextLevel){startLevel();continue;}

                state.levelActive=false;state.gameplay=nullptr;
                gameplay.reset();
                app.GetDInput()->Clear();
                if(destination==LevelDestination::Ending){
                    diagnostics::Mark("ending.load.begin");
                    SceneData scene;
                    if(!BuildEndingScene(loadBitmap,loadModel,scene,error))throw std::runtime_error(error);
                    ending.emplace(std::move(scene.bitmapSizes));
                    if(!renderer.SetLevel(std::move(scene),levelVertex,levelFragment,error))throw std::runtime_error(error);
                    app.SetState(XApplication::START_ENDING);
                    app.GetMidiList()->Play(0);
                    diagnostics::Mark("ending.active");
                }else{
                    diagnostics::Mark("menu.return.create");
                    if(customPlaying){app.GetLevelStatus()=campaignLevel;customPlaying=false;app.SetState(XApplication::START_TITLE);}
                    app.FrameMove(1);
                    diagnostics::Mark("menu.return.active");
                    state.traceMenuReturn=true;
                    menuDirty=true;
                }
                last=Clock::now();continue;
            }
            if(ending&&ending->Finished()){
                if(!renderer.Use2D(error))throw std::runtime_error(error);
                ending.reset();
                app.GetDInput()->Clear();
                app.SetState(disableIntro?XApplication::START_TITLE:XApplication::START_LOGO);
                app.FrameMove(1);
                menuDirty=true;
                diagnostics::Mark("ending.closed");
                last=Clock::now();continue;
            }
            if(state.levelActive&&state.restartLevel){
                gameplay->Restart();state.restartLevel=false;state.transition={};
                if(bossMusicStopped){app.GetMidiList()->Play(magebros::vulkan::MusicForLevel(activeLevel));bossMusicStopped=false;}
                snapshots.Reset(*gameplay);hudDirty=true;last=Clock::now();
            }
            RECT client{};
            if(!GetClientRect(window,&client))throw std::runtime_error("Cannot read window size.");
            const auto width=static_cast<std::uint32_t>(client.right-client.left);
            const auto height=static_cast<std::uint32_t>(client.bottom-client.top);
            if(!width||!height){
                WaitMessage();last=Clock::now();fps.Reset(last,renderer.PresentedFrames());continue;
            }
            const auto beforePresent=renderer.PresentedFrames();
            const int fpsValue=displayFps?fps.Value():-1;
            if(editor){
                if(editorPreview&&(editorDrawRow!=editor->z||editorDrawWidth!=width||editorDrawHeight!=height)){
                    editorPreview->SetViewport(width,height);
                    editorPreview->SetEditorCameraZ(editor->z*40.0f+20.0f);
                    editorDraws.clear();for(const auto& part:editorPreview->Draws())editorDraws.push_back(ToSceneDraw(part));
                    editorDrawRow=editor->z;editorDrawWidth=width;editorDrawHeight=height;
                }
                actors=editorDraws;
                if(editorPreview){
                    std::vector<legacy::DrawPart> fpsDraws;editorPreview->BuildHudDraws(fpsDraws,fps.Value());
                    for(const auto& part:fpsDraws)if((part.resource&0xfff0u)==legacy::HudDrawResource(0x0bf)||
                        (part.resource&0xfff0u)==legacy::HudDrawResource(0x0bb))actors.push_back(ToSceneDraw(part));
                }
                if(!mapBrowser&&!editorBrowser&&!editor->chooseWorld){
                    SceneDraw marker{};marker.resource=ParticleResource(0x1a5);
                    const int h=editor->map.Height(editor->x,editor->z);
                    marker.position={editor->x*40.0f+20.0f,(std::max)(0,h)*25.0f+1.0f,editor->z*40.0f+20.0f};
                    marker.scale=32.0f;marker.alpha=.8f;actors.push_back(marker);
                }
                for(unsigned i=0;i<editorLabels.size();++i){
                    if(editorLabels[i].width<=2)continue;
                    SceneDraw draw{};draw.resource=HudResource(kPauseMenuLabelIds[i]);
                    draw.position={320.0f-editorLabels[i].width/4.0f,10.0f+i*32.0f,0};draw.screenSpace=true;actors.push_back(draw);
                }
                const int h=editor->map.Height(editor->x,editor->z);
                const auto matrix=LevelCameraMatrix(editor->z*40.0f+20.0f,width,height,120.0f+(std::max)(0,h)*25.0f);
                if(!renderer.PresentLevel(sceneBackground,width,height,matrix,actors,error,0))throw std::runtime_error(error);
            }else if(state.levelActive){
                const float fraction=state.transition.Simulating()&&!state.pause.Paused()?std::clamp(std::chrono::duration<float>(now-last).count()/
                    std::chrono::duration<float>(kGameTick).count(),0.0f,1.0f):1.0f;
                const auto matrix=LevelCameraMatrix(snapshots.CameraZ(fraction),width,height,snapshots.CameraY(fraction));
                if(hudDirty){gameplay->BuildHudDraws(hud,fpsValue);hudDirty=false;}
                snapshots.BuildDraws(actors,hud,fraction);
                state.transition.AppendDraws(actors);
                if(state.pause.Paused()){
                    const auto& first=gameplay->Status(0);
                    const auto& second=gameplay->Status(1);
                    state.pause.AppendDraws(actors,{{{first.magicLevel,first.wandType,true},
                                                   {second.magicLevel,second.wandType,!app.singlePlayer}}},
                                                   state.musicVolume,
                                                   {{characterLabels[0].width/2.0f,characterLabels[2].width/2.0f}},
                                                   {{wandLabels[0].width/2.0f,wandLabels[2].width/2.0f}},
                                                   {{pauseMenuLabels[0].width/2.0f,
                                                     pauseMenuLabels[2].width/2.0f,
                                                     pauseMenuLabels[4].width/2.0f,
                                                     pauseMenuLabels[6].width/2.0f,
                                                     pauseMenuLabels[8].width/2.0f,
                                                     pauseMenuLabels[10].width/2.0f,pauseMenuLabels[12].width/2.0f,
                                                     pauseMenuLabels[14].width/2.0f,pauseMenuLabels[16].width/2.0f,
                                                     pauseMenuLabels[18].width/2.0f,pauseMenuLabels[20].width/2.0f,pauseMenuLabels[22].width/2.0f,pauseMenuLabels[24].width/2.0f,pauseMenuLabels[26].width/2.0f,pauseMenuLabels[28].width/2.0f,pauseMenuLabels[30].width/2.0f,pauseMenuLabels[32].width/2.0f}});
                }
                if(!renderer.PresentLevel(sceneBackground,width,height,matrix,actors,error,snapshots.WaterTicks(fraction)))
                    throw std::runtime_error(error);
            }else if(ending){
                ending->BuildDraws(actors,fpsValue);
                if(!renderer.PresentLevel(0xff000000u,width,height,EndingCameraMatrix(),actors,error,ending->ScrollTicks()))
                    throw std::runtime_error(error);
            }else{
                if(menuDirty){
                    if(state.traceMenuReturn)diagnostics::Mark("menu.return.first.render");
                    app.Render(fpsValue);menuDirty=false;
                    ++menuRevision;
                }
                const auto& pixels=app.GetBackBuffer()->bitmap;
                const ImageView image{pixels.pixels.data(),static_cast<std::uint32_t>(pixels.width),
                    static_cast<std::uint32_t>(pixels.height),static_cast<std::uint32_t>(pixels.width),
                    true,menuRevision};
                if(!renderer.Present(image,width,height,error))throw std::runtime_error(error);
            }
            if(renderer.PresentedFrames()!=beforePresent){
                const auto* mode=renderer.PresentationMode();
                if(loggedPresentMode!=mode){
                    char line[96]{};
                    std::snprintf(line,sizeof(line),"Vulkan present mode: %s\r\n",mode);
                    diagnostics::Write(line);loggedPresentMode=mode;
                }
                if(state.traceMenuReturn&&!state.levelActive){
                    diagnostics::Mark("menu.return.first.presented");state.traceMenuReturn=false;
                }
                if(logLevelRenderSize&&state.levelActive){
                    const auto render=renderer.LevelRenderSize();
                    char line[120]{};
                    std::snprintf(line,sizeof(line),"3D render %ux%u; window %ux%u\r\n",render.width,render.height,width,height);
                    diagnostics::Write(line);logLevelRenderSize=false;
                    diagnostics::Mark("level.first.render");
                }
            }
        }
        state.app=nullptr;
        renderer.Shutdown();
        diagnostics::Mark("application.exit");
#ifdef _WIN32
        return static_cast<int>(message.wParam);
#else
        return 0;
#endif
    }catch(const std::exception& error){
        diagnostics::Write(error.what());diagnostics::Write("\r\n");
#ifdef _WIN32
        MessageBoxA(nullptr,error.what(),"Mage Bros.",MB_OK|MB_ICONERROR);
#else
        std::fprintf(stderr,"Mage Bros.: %s\n",error.what());
#endif
        return 1;
    }
}
