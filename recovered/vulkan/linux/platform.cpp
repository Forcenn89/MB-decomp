#include "platform.hpp"
#include "enhanced_seed.hpp"
#include "../menu/asset_paths.hpp"
#include <algorithm>
#include <codecvt>
#include <locale>
#include <stdexcept>
#include <map>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace magebros::vulkan {
namespace {
bool audioReady=false;
struct PadDevice {
    SDL_JoystickID id=-1;
    SDL_GameController* controller=nullptr;
    SDL_Joystick* joystick=nullptr;
    ~PadDevice(){if(controller)SDL_GameControllerClose(controller);else if(joystick)SDL_JoystickClose(joystick);}
};
std::array<std::unique_ptr<PadDevice>,8> pads;
float Axis(Sint16 v){return std::clamp(v/32767.0f,-1.f,1.f);}
std::uint8_t Trigger(Sint16 v){return static_cast<std::uint8_t>(std::clamp(v/128,0,255));}
}
std::filesystem::path ExecutableDirectory(){return std::filesystem::read_symlink("/proc/self/exe").parent_path();}
std::string Utf8(const std::wstring& s){return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(s);}
std::wstring Wide(const std::string& s){return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(s);}
std::filesystem::path SoundfontPath() {
    return ExecutableDirectory()/"linux-data/GeneralUser-GS.sf2";
}
LinuxSession::LinuxSession(){
    const auto root=ExecutableDirectory();
    if(!EnsureEnhanced(root/"linux-data/enhanced-defaults",root/"Enhanced"))
        std::fprintf(stderr,"Enhanced defaults could not be fully installed. Check directory permissions and linux-data/enhanced-defaults.\n");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK)!=0)throw std::runtime_error(SDL_GetError());
    SDL_StopTextInput();
    if(TTF_Init()!=0){SDL_Quit();throw std::runtime_error(TTF_GetError());}
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)==0){
        Mix_Init(MIX_INIT_MP3|MIX_INIT_MID);
        const auto font=SoundfontPath();
        if(std::filesystem::is_regular_file(font))
            Mix_SetSoundFonts(font.c_str());
        if(Mix_OpenAudio(44100,AUDIO_S16SYS,2,1024)==0){
            Mix_AllocateChannels(64);audioOpen_=audioReady=true;
        }else std::fprintf(stderr,"Audio unavailable: %s\n",Mix_GetError());
    }
}
LinuxSession::~LinuxSession(){
    for(auto& pad:pads)pad.reset();
    if(audioOpen_){Mix_HaltMusic();Mix_HaltChannel(-1);Mix_CloseAudio();}
    audioReady=false;Mix_Quit();TTF_Quit();SDL_Quit();
}
bool LinuxAudioReady(){return audioReady;}
TTF_Font* OpenLinuxFont(int size){
    for(const char* filename:{"/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
                              "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"}){
        if(auto* font=TTF_OpenFont(filename,size))return font;
    }
    throw std::runtime_error("DejaVu Sans Bold not found. Install ttf-dejavu.");
}
MenuBitmap LinuxBitmap(const std::filesystem::path& file){
    using Ptr=std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)>;
    Ptr raw(SDL_LoadBMP(file.c_str()),SDL_FreeSurface);
    if(!raw)throw std::runtime_error("Cannot load bitmap "+file.string()+": "+SDL_GetError());
    Ptr converted(SDL_ConvertSurfaceFormat(raw.get(),SDL_PIXELFORMAT_ARGB8888,0),SDL_FreeSurface);
    if(!converted)throw std::runtime_error(SDL_GetError());
    MenuBitmap b;b.width=converted->w;b.height=converted->h;b.opaque=true;
    b.pixels.resize(static_cast<std::size_t>(b.width)*b.height);
    if(SDL_LockSurface(converted.get())!=0)throw std::runtime_error(SDL_GetError());
    for(int y=0;y<b.height;++y){
        auto* out=b.pixels.data()+static_cast<std::size_t>(y)*b.width;
        std::memcpy(out,static_cast<const char*>(converted->pixels)+y*converted->pitch,b.width*4);
        for(int x=0;x<b.width;++x)out[x]|=0xff000000u;
    }
    SDL_UnlockSurface(converted.get());
    return b;
}
void ReserveMapFile(const std::filesystem::path& path){
    int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)throw std::runtime_error("NAME EXISTS OR CANNOT SAVE");
    close(fd);
}
int MessageBoxA(HWND window,const char* text,const char* title,int flags){
    auto* parent=static_cast<SDL_Window*>(window);
    if(flags&MB_YESNO){
        const SDL_MessageBoxButtonData buttons[]={{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"No"},
                                                  {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,IDYES,"Yes"}};
        SDL_MessageBoxData data{SDL_MESSAGEBOX_WARNING,parent,title,text,2,buttons,nullptr};
        int selected=0;
        if(SDL_ShowMessageBox(&data,&selected)!=0)return 0;
        return selected;
    }
    if(SDL_ShowSimpleMessageBox(flags&MB_ICONERROR?SDL_MESSAGEBOX_ERROR:SDL_MESSAGEBOX_INFORMATION,
                                title,text,parent)!=0)std::fprintf(stderr,"%s: %s\n",title,text);
    return 0;
}
int MessageBoxW(HWND window,const wchar_t* text,const wchar_t* title,int flags){
    return MessageBoxA(window,Utf8(text).c_str(),Utf8(title).c_str(),flags);
}
// Translate SDL physical (USB HID) scancodes to the existing PC set-1 key IDs.
// Extended keys retain their 0x80 bit, so keypad/nav and left/right modifiers differ.
int LinuxScan(SDL_Scancode k){
    static constexpr int letters[]={0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c};
    if(k>=SDL_SCANCODE_A&&k<=SDL_SCANCODE_Z)return letters[k-SDL_SCANCODE_A];
    if(k>=SDL_SCANCODE_1&&k<=SDL_SCANCODE_0)return 2+k-SDL_SCANCODE_1;
    if(k>=SDL_SCANCODE_F1&&k<=SDL_SCANCODE_F10)return 0x3b+k-SDL_SCANCODE_F1;
    switch(k){
    case SDL_SCANCODE_ESCAPE:return 1;case SDL_SCANCODE_MINUS:return 0x0c;
    case SDL_SCANCODE_EQUALS:return 0x0d;case SDL_SCANCODE_BACKSPACE:return 0x0e;
    case SDL_SCANCODE_TAB:return 0x0f;case SDL_SCANCODE_LEFTBRACKET:return 0x1a;
    case SDL_SCANCODE_RIGHTBRACKET:return 0x1b;case SDL_SCANCODE_RETURN:return 0x1c;
    case SDL_SCANCODE_LCTRL:return 0x1d;case SDL_SCANCODE_SEMICOLON:return 0x27;
    case SDL_SCANCODE_APOSTROPHE:return 0x28;case SDL_SCANCODE_GRAVE:return 0x29;
    case SDL_SCANCODE_LSHIFT:return 0x2a;case SDL_SCANCODE_BACKSLASH:return 0x2b;
    case SDL_SCANCODE_NONUSBACKSLASH:return 0x56;
    case SDL_SCANCODE_COMMA:return 0x33;case SDL_SCANCODE_PERIOD:return 0x34;
    case SDL_SCANCODE_SLASH:return 0x35;case SDL_SCANCODE_RSHIFT:return 0x36;
    case SDL_SCANCODE_KP_MULTIPLY:return 0x37;case SDL_SCANCODE_LALT:return 0x38;
    case SDL_SCANCODE_SPACE:return 0x39;case SDL_SCANCODE_CAPSLOCK:return 0x3a;
    case SDL_SCANCODE_NUMLOCKCLEAR:return 0x45;case SDL_SCANCODE_SCROLLLOCK:return 0x46;
    case SDL_SCANCODE_KP_7:return 0x47;case SDL_SCANCODE_KP_8:return 0x48;
    case SDL_SCANCODE_KP_9:return 0x49;case SDL_SCANCODE_KP_MINUS:return 0x4a;
    case SDL_SCANCODE_KP_4:return 0x4b;case SDL_SCANCODE_KP_5:return 0x4c;
    case SDL_SCANCODE_KP_6:return 0x4d;case SDL_SCANCODE_KP_PLUS:return 0x4e;
    case SDL_SCANCODE_KP_1:return 0x4f;case SDL_SCANCODE_KP_2:return 0x50;
    case SDL_SCANCODE_KP_3:return 0x51;case SDL_SCANCODE_KP_0:return 0x52;
    case SDL_SCANCODE_KP_PERIOD:return 0x53;case SDL_SCANCODE_F11:return 0x57;
    case SDL_SCANCODE_F12:return 0x58;case SDL_SCANCODE_KP_ENTER:return 0x9c;
    case SDL_SCANCODE_RCTRL:return 0x9d;case SDL_SCANCODE_KP_DIVIDE:return 0xb5;
    case SDL_SCANCODE_PRINTSCREEN:return 0xb7;case SDL_SCANCODE_RALT:return 0xb8;
    case SDL_SCANCODE_HOME:return 0xc7;case SDL_SCANCODE_UP:return 0xc8;
    case SDL_SCANCODE_PAGEUP:return 0xc9;case SDL_SCANCODE_LEFT:return 0xcb;
    case SDL_SCANCODE_RIGHT:return 0xcd;case SDL_SCANCODE_END:return 0xcf;
    case SDL_SCANCODE_DOWN:return 0xd0;case SDL_SCANCODE_PAGEDOWN:return 0xd1;
    case SDL_SCANCODE_INSERT:return 0xd2;case SDL_SCANCODE_DELETE:return 0xd3;
    case SDL_SCANCODE_LGUI:return 0xdb;case SDL_SCANCODE_RGUI:return 0xdc;
    case SDL_SCANCODE_APPLICATION:return 0xdd;case SDL_SCANCODE_PAUSE:return 0xc5;
    default:return -1;
    }
}
std::array<GamepadState,8> ReadLinuxControllers(){
    SDL_JoystickUpdate();
    for(auto& p:pads)if(p&&!SDL_JoystickGetAttached(p->joystick))p.reset();
    for(int i=0;i<SDL_NumJoysticks();++i){
        auto id=SDL_JoystickGetDeviceInstanceID(i);
        if(id<0||std::any_of(pads.begin(),pads.end(),[&](const auto& p){return p&&p->id==id;}))continue;
        bool standard=SDL_IsGameController(i);
        int start=standard?0:4;
        for(int slot=start;slot<start+4;++slot)if(!pads[slot]){
            auto p=std::make_unique<PadDevice>();p->id=id;
            if(standard){p->controller=SDL_GameControllerOpen(i);if(p->controller)p->joystick=SDL_GameControllerGetJoystick(p->controller);}
            else p->joystick=SDL_JoystickOpen(i);
            if(p->joystick)pads[slot]=std::move(p);
            break;
        }
    }
    std::array<GamepadState,8> result{};
    for(unsigned i=0;i<pads.size();++i){
        if(!pads[i])continue;
        auto& out=result[i];auto& p=*pads[i];out.connected=true;out.deviceSlot=i;
        if(p.controller){
            out.api=1;
            const auto axis=[&](SDL_GameControllerAxis a){return SDL_GameControllerGetAxis(p.controller,a);};
            out.x=Axis(axis(SDL_CONTROLLER_AXIS_LEFTX));out.y=-Axis(axis(SDL_CONTROLLER_AXIS_LEFTY));
            out.rightX=Axis(axis(SDL_CONTROLLER_AXIS_RIGHTX));out.rightY=-Axis(axis(SDL_CONTROLLER_AXIS_RIGHTY));
            out.leftTrigger=Trigger(axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT));out.rightTrigger=Trigger(axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
            // Preserve XInput bit positions for the existing binding format.
            constexpr SDL_GameControllerButton buttons[]={SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
              SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_BACK,
              SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
              SDL_CONTROLLER_BUTTON_GUIDE,SDL_CONTROLLER_BUTTON_INVALID,SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y};
            for(unsigned bit=0;bit<16;++bit)if(buttons[bit]!=SDL_CONTROLLER_BUTTON_INVALID&&SDL_GameControllerGetButton(p.controller,buttons[bit]))out.rawButtons|=1u<<bit;
            if(out.rawButtons&1)out.directions|=kGamepadUp;
            if(out.rawButtons&2)out.directions|=kGamepadDown;
            if(out.rawButtons&4)out.directions|=kGamepadLeft;
            if(out.rawButtons&8)out.directions|=kGamepadRight;
            if(out.rawButtons&(1u<<12))out.buttons|=kGamepadJump|kGamepadConfirm;
            if((out.rawButtons&(1u<<14))||out.rightTrigger>=30)out.buttons|=kGamepadFire;
            if(out.rawButtons&(1u<<4))out.buttons|=kGamepadConfirm;
            if(out.rawButtons&((1u<<5)|(1u<<13)))out.buttons|=kGamepadCancel;
        }else{
            out.api=2;out.x=Axis(SDL_JoystickGetAxis(p.joystick,0));out.y=-Axis(SDL_JoystickGetAxis(p.joystick,1));
            const int n=std::min(32,SDL_JoystickNumButtons(p.joystick));
            for(int bit=0;bit<n;++bit)if(SDL_JoystickGetButton(p.joystick,bit))out.rawButtons|=1u<<bit;
            for(int h=0;h<SDL_JoystickNumHats(p.joystick);++h){
                const auto hat=SDL_JoystickGetHat(p.joystick,h);
                if(hat&SDL_HAT_UP)out.rawPovDirections|=kGamepadUp;if(hat&SDL_HAT_DOWN)out.rawPovDirections|=kGamepadDown;
                if(hat&SDL_HAT_LEFT)out.rawPovDirections|=kGamepadLeft;if(hat&SDL_HAT_RIGHT)out.rawPovDirections|=kGamepadRight;
            }
            out.directions=out.rawPovDirections;
        }
    }
    return result;
}
bool LinuxCapturePad(ActionBinding& binding,std::uint8_t& slot,const std::array<GamepadState,8>& previous){
    const auto current=ReadLinuxControllers();
    for(unsigned i=0;i<current.size();++i){
        if(!current[i].connected)continue;
        const auto test=[&](GamepadBindingType type,int count){
            for(int c=0;c<count;++c){
                ActionBinding b{0xff,type,static_cast<std::uint8_t>(c)};
                if(GamepadActionDown(current[i],b,GameAction::Fire)&&!GamepadActionDown(previous[i],b,GameAction::Fire)){
                    binding=b;slot=current[i].deviceSlot;return true;
                }
            }
            return false;
        };
        if(current[i].api==1){if(test(GamepadBindingType::XInputButton,18)||test(GamepadBindingType::XInputAxis,8))return true;}
        else if(test(GamepadBindingType::DirectInputButton,32)||test(GamepadBindingType::DirectInputPov,4)||test(GamepadBindingType::DirectInputAxis,4))return true;
    }
    return false;
}
std::string LinuxBindingName(const ActionBinding& b){
    if(b.keyboardScan!=0xff){
        for(int n=0;n<SDL_NUM_SCANCODES;++n){auto c=static_cast<SDL_Scancode>(n);if(LinuxScan(c)==b.keyboardScan)return SDL_GetScancodeName(c);}
        return "Key "+std::to_string(b.keyboardScan);
    }
    if(b.gamepadType==GamepadBindingType::None)return "None";
    const std::string code=std::to_string(b.gamepadCode+1);
    switch(b.gamepadType){
    case GamepadBindingType::XInputButton:{
        constexpr const char* names[]={"D-pad Up","D-pad Down","D-pad Left","D-pad Right","Start","Back","L3","R3","LB","RB","Guide","?","A","B","X","Y","LT","RT"};
        if(b.gamepadCode<18)return names[b.gamepadCode];break;}
    case GamepadBindingType::XInputAxis:case GamepadBindingType::DirectInputAxis:{
        constexpr const char* names[]={"Stick Left","Stick Right","Stick Down","Stick Up","R-stick Left","R-stick Right","R-stick Down","R-stick Up"};
        if(b.gamepadCode<8)return names[b.gamepadCode];break;}
    case GamepadBindingType::DirectInputPov:{
        constexpr const char* names[]={"Hat Up","Hat Right","Hat Down","Hat Left"};
        if(b.gamepadCode<4)return names[b.gamepadCode];break;}
    default:break;
    }
    return "Pad "+code;
}
}
