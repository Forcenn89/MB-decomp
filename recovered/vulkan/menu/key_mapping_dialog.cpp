#include "key_mapping_dialog.hpp"
#include "launcher_resource.h"

#include <windows.h>
#include <commctrl.h>
#include <xinput.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>

// Some Windows SDK DirectInput headers omit this data-format flag.
#ifndef DIDFT_OPTIONAL
#define DIDFT_OPTIONAL 0x80000000
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace magebros::vulkan {
namespace {

constexpr UINT_PTR kCaptureTimer = 1;
constexpr UINT kActionCount = static_cast<UINT>(GameAction::Count);

struct CapturedBinding {
    std::uint8_t controllerSlot = 0;
    GamepadBindingType type = GamepadBindingType::None;
    std::uint8_t code = 0;
    std::wstring label;
};

std::wstring KeyName(std::uint8_t scan) {
    const LONG keyNameCode = (static_cast<LONG>(scan & 0x7f) << 16) |
                             ((scan & 0x80) ? (1L << 24) : 0);
    wchar_t name[80]{};
    if (GetKeyNameTextW(keyNameCode, name, static_cast<int>(std::size(name))) > 0) {
        std::wstring result=name;
        if(result==L"Escape")return L"Esc";
        if(result==L"Return")return L"Enter";
        if(result==L"Left Control"||result==L"Left Ctrl")return L"L-Ctrl";
        if(result==L"Right Control"||result==L"Right Ctrl")return L"R-Ctrl";
        if(result==L"Left Shift")return L"L-Shift";
        if(result==L"Right Shift")return L"R-Shift";
        return result;
    }
    wchar_t fallback[24]{};
    swprintf_s(fallback, L"Key %02X", scan);
    return fallback;
}

std::wstring GamepadName(const ActionBinding& binding, GameAction action) {
    switch (binding.gamepadType) {
    case GamepadBindingType::None: return {};
    case GamepadBindingType::Standard: {
        static constexpr const wchar_t* names[] = {
            L"Pad U", L"Pad D", L"Pad L", L"Pad R",
            L"Pad Back", L"Pad Fire", L"Pad Start", L"Pad Jump"
        };
        const auto index = static_cast<std::size_t>(action);
        return index < std::size(names) ? names[index] : L"Pad";
    }
    case GamepadBindingType::XInputButton: {
        static constexpr const wchar_t* names[] = {
            L"XI D-Up", L"XI D-Down", L"XI D-Left", L"XI D-Right",
            L"XI Start", L"XI Back", L"XI LS", L"XI RS", L"XI LB", L"XI RB",
            L"XI ?", L"XI ?", L"XI A", L"XI B", L"XI X", L"XI Y"
        };
        if (binding.gamepadCode == 16) return L"XI LT";
        if (binding.gamepadCode == 17) return L"XI RT";
        if (binding.gamepadCode < 16) return names[binding.gamepadCode];
        return L"XI Button";
    }
    case GamepadBindingType::XInputAxis: {
        static constexpr const wchar_t* names[] = {
            L"XI L-X", L"XI L+X", L"XI L-Y", L"XI L+Y",
            L"XI R-X", L"XI R+X", L"XI R-Y", L"XI R+Y"
        };
        return binding.gamepadCode < std::size(names) ? names[binding.gamepadCode] : L"XI Axis";
    }
    case GamepadBindingType::DirectInputButton: {
        wchar_t name[24]{};
        swprintf_s(name, L"DI B%u", static_cast<unsigned>(binding.gamepadCode) + 1);
        return name;
    }
    case GamepadBindingType::DirectInputPov: {
        static constexpr const wchar_t* names[] = {L"DI Hat U", L"DI Hat R", L"DI Hat D", L"DI Hat L"};
        return binding.gamepadCode < std::size(names) ? names[binding.gamepadCode] : L"DI Hat";
    }
    case GamepadBindingType::DirectInputAxis: {
        static constexpr const wchar_t* names[] = {L"DI -X", L"DI +X", L"DI -Y", L"DI +Y"};
        return binding.gamepadCode < std::size(names) ? names[binding.gamepadCode] : L"DI Axis";
    }
    }
    return {};
}

std::wstring BindingLabel(const ActionBinding& binding, GameAction action) {
    if (binding.keyboardScan != 0xff) return KeyName(binding.keyboardScan);
    const auto padName = GamepadName(binding, action);
    return padName.empty() ? L"Unassigned" : padName;
}

struct CaptureState {
    KeyMapping edited;
    const std::function<bool(const KeyMapping&)>& persist;
    HWND dialog = nullptr;
    HHOOK keyboardHook = nullptr;
    int waitingPlayer = -1;
    int waitingAction = -1;
    std::uint8_t pendingKeyboardScan = 0xff;
    bool keyboardCapturePending = false;
    std::array<bool,256> keyboardWasDown{};
    bool keyboardPollInitialized = false;
    std::array<bool,256> swallowedKeyboardKeys{};
    class ControllerCapture* controllers = nullptr;
};

CaptureState* activeCaptureState = nullptr;

void SeedKeyboardFallback(CaptureState& state) {
    for(UINT key=0;key<state.keyboardWasDown.size();++key)
        state.keyboardWasDown[key]=(GetAsyncKeyState(static_cast<int>(key))&0x8000)!=0;
    state.keyboardPollInitialized=true;
}

std::optional<std::uint8_t> PollKeyboardFallback(CaptureState& state) {
    if(!state.keyboardPollInitialized){SeedKeyboardFallback(state);return std::nullopt;}
    std::optional<std::uint8_t> captured;
    for(UINT key=8;key<state.keyboardWasDown.size();++key){
        if(key==VK_SHIFT||key==VK_CONTROL||key==VK_MENU)continue;
        const bool down=(GetAsyncKeyState(static_cast<int>(key))&0x8000)!=0;
        const bool rising=down&&!state.keyboardWasDown[key];
        state.keyboardWasDown[key]=down;
        if(!rising||captured)continue;
        const UINT mapped=MapVirtualKeyW(key,MAPVK_VK_TO_VSC_EX);
        const auto scan=static_cast<std::uint8_t>(mapped&0x7f);
        if(!scan)continue;
        captured=static_cast<std::uint8_t>(scan|((mapped&0xff00)?0x80:0));
    }
    return captured;
}

LRESULT CALLBACK CaptureKeyboardProc(int code, WPARAM message, LPARAM data) {
    auto* state=activeCaptureState;
    if(code==HC_ACTION&&state){
        const auto* key=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
        if(key&&key->vkCode<state->swallowedKeyboardKeys.size()){
            const auto vk=static_cast<std::size_t>(key->vkCode);
            if(state->swallowedKeyboardKeys[vk]){
                if(key->flags&LLKHF_UP)state->swallowedKeyboardKeys[vk]=false;
                return 1;
            }
            if(state->waitingPlayer>=0&&!state->keyboardCapturePending&&
               GetForegroundWindow()==state->dialog&&
               (message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&
               !(key->flags&LLKHF_UP)&&key->scanCode){
                state->pendingKeyboardScan=static_cast<std::uint8_t>(key->scanCode&0x7f);
                if(key->flags&LLKHF_EXTENDED)state->pendingKeyboardScan|=0x80;
                state->keyboardCapturePending=true;
                state->swallowedKeyboardKeys[vk]=true;
                return 1;
            }
        }
    }
    return CallNextHookEx(state?state->keyboardHook:nullptr,code,message,data);
}

class ControllerCapture {
    struct DirectState { LONG x = 0, y = 0; DWORD pov = 0xffffffffu; BYTE buttons[32]{}; };
    struct DirectDevice { IDirectInputDevice8A* handle = nullptr; };
    struct XInputSample { XINPUT_GAMEPAD gamepad{}; bool connected = false; };
    struct DirectSample { DirectState state{}; bool connected = false; };
    static constexpr std::size_t kMaxDevices = 4;

    static const GUID& InputInterfaceId() {
        static const GUID value = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
        return value;
    }
    static const GUID& AxisXId() {
        static const GUID value = {0xa36d02e0, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
        return value;
    }
    static const GUID& AxisYId() {
        static const GUID value = {0xa36d02e1, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
        return value;
    }
    static const GUID& PovId() {
        static const GUID value = {0xa36d02f2, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
        return value;
    }
    static const GUID& ButtonId() {
        static const GUID value = {0xa36d02f0, 0xc9f3, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
        return value;
    }

public:
    explicit ControllerCapture(HWND window) : window_(window) {
        for (const char* name : {"xinput1_4.dll", "xinput9_1_0.dll"}) {
            xinputModule_ = LoadLibraryA(name);
            if (!xinputModule_) continue;
            getXInput_ = reinterpret_cast<GetXInputState>(GetProcAddress(xinputModule_, "XInputGetState"));
            if (getXInput_) break;
            FreeLibrary(xinputModule_);
            xinputModule_ = nullptr;
        }
        dinputModule_ = LoadLibraryA("dinput8.dll");
        if (!dinputModule_) return;
        const auto create = reinterpret_cast<CreateInput>(GetProcAddress(dinputModule_, "DirectInput8Create"));
        if (!create || FAILED(create(GetModuleHandleA(nullptr), DIRECTINPUT_VERSION,
                                    InputInterfaceId(), reinterpret_cast<void**>(&input_), nullptr))) {
            input_ = nullptr;
            return;
        }
        BuildFormat();
        input_->EnumDevices(DI8DEVCLASS_GAMECTRL, &Enumerate, this, DIEDFL_ATTACHEDONLY);
    }

    ~ControllerCapture() {
        for (auto& device : devices_) if (device.handle) {
            device.handle->Unacquire();
            device.handle->Release();
        }
        if (input_) input_->Release();
        if (dinputModule_) FreeLibrary(dinputModule_);
        if (xinputModule_) FreeLibrary(xinputModule_);
    }

    std::optional<CapturedBinding> Poll(GameAction action) {
        std::array<XInputSample, 4> xinput{};
        if (getXInput_) for (DWORD i = 0; i < xinput.size(); ++i) {
            XINPUT_STATE sample{};
            if (getXInput_(i, &sample) == ERROR_SUCCESS) {
                xinput[i].connected = true;
                xinput[i].gamepad = sample.Gamepad;
            }
        }
        std::array<DirectSample, kMaxDevices> direct{};
        for (std::size_t i = 0; i < devices_.size() && i < direct.size(); ++i) {
            auto* device = devices_[i].handle;
            if (!device) continue;
            HRESULT hr = device->Poll();
            if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) {
                (void)device->Acquire();
                hr = device->Poll();
            }
            DirectState sample{};
            hr = device->GetDeviceState(sizeof(sample), &sample);
            if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) {
                (void)device->Acquire();
                (void)device->Poll();
                hr = device->GetDeviceState(sizeof(sample), &sample);
            }
            if (SUCCEEDED(hr)) direct[i] = {sample, true};
        }

        std::optional<CapturedBinding> captured;
        if (initialized_) {
            captured = FindNewXInput(xinput, action);
            if (!captured) captured = FindNewDirectInput(direct, action);
        }
        previousXInput_ = xinput;
        previousDirect_ = direct;
        initialized_ = true;
        return captured;
    }

private:
    using GetXInputState = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
    using CreateInput = HRESULT (WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
    HWND window_ = nullptr;
    HMODULE xinputModule_ = nullptr;
    HMODULE dinputModule_ = nullptr;
    GetXInputState getXInput_ = nullptr;
    IDirectInput8A* input_ = nullptr;
    std::array<DIOBJECTDATAFORMAT, 35> objects_{};
    DIDATAFORMAT format_{};
    std::vector<DirectDevice> devices_;
    std::array<XInputSample, 4> previousXInput_{};
    std::array<DirectSample, kMaxDevices> previousDirect_{};
    bool initialized_ = false;

    static DWORD PovDirections(DWORD pov) {
        if (pov == 0xffffffffu) return 0;
        DWORD result = 0;
        if (pov < 2250u || pov >= 33750u) result |= kGamepadUp;
        if (pov >= 6750u && pov < 15750u) result |= kGamepadRight;
        if (pov >= 15750u && pov < 24750u) result |= kGamepadDown;
        if (pov >= 24750u && pov < 33750u) result |= kGamepadLeft;
        return result;
    }

    static LONG AxisRange(LONG value) {
        return (std::clamp)(value, -1000L, 1000L);
    }

    std::optional<CapturedBinding> FindNewXInput(const std::array<XInputSample, 4>& now,
                                                 GameAction action) const {
        static constexpr const wchar_t* buttonNames[] = {
            L"D-Pad Up", L"D-Pad Down", L"D-Pad Left", L"D-Pad Right",
            L"Start", L"Back", L"Left stick", L"Right stick", L"Left shoulder",
            L"Right shoulder", L"Unused", L"Unused", L"A", L"B", L"X", L"Y"
        };
        for (std::size_t pad = 0; pad < now.size(); ++pad) {
            if (!now[pad].connected || !previousXInput_[pad].connected) continue;
            const auto before = previousXInput_[pad].gamepad.wButtons;
            const auto current = now[pad].gamepad.wButtons;
            for (std::uint8_t bit = 0; bit < 16; ++bit) {
                if (bit == 10 || bit == 11) continue;
                if ((current & (1u << bit)) && !(before & (1u << bit))) {
                    wchar_t label[80]{};
                    swprintf_s(label, L"XInput %u %s", static_cast<unsigned>(pad + 1), buttonNames[bit]);
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputButton,
                                           bit, label};
                }
            }
            if (now[pad].gamepad.bLeftTrigger >= 30 && previousXInput_[pad].gamepad.bLeftTrigger < 30)
                return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputButton, 16,
                                       L"XInput Left Trigger"};
            if (now[pad].gamepad.bRightTrigger >= 30 && previousXInput_[pad].gamepad.bRightTrigger < 30)
                return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputButton, 17,
                                       L"XInput Right Trigger"};
            if (IsDirectionAction(action)) {
                const auto& currentAxis = now[pad].gamepad;
                const auto& oldAxis = previousXInput_[pad].gamepad;
                const auto addAxis = [&](bool active, bool wasActive, std::uint8_t code,
                                         const wchar_t* name) -> std::optional<CapturedBinding> {
                    if (!active || wasActive) return std::nullopt;
                    wchar_t label[80]{};
                    swprintf_s(label, L"XInput %u %s", static_cast<unsigned>(pad + 1), name);
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputAxis,
                                           code, label};
                };
                if (auto value = addAxis(currentAxis.sThumbLX < -22000, oldAxis.sThumbLX < -22000, 0, L"Left -X")) return value;
                if (auto value = addAxis(currentAxis.sThumbLX > 22000, oldAxis.sThumbLX > 22000, 1, L"Left +X")) return value;
                if (auto value = addAxis(currentAxis.sThumbLY < -22000, oldAxis.sThumbLY < -22000, 2, L"Left -Y")) return value;
                if (auto value = addAxis(currentAxis.sThumbLY > 22000, oldAxis.sThumbLY > 22000, 3, L"Left +Y")) return value;
                if (currentAxis.sThumbRX < -22000 && oldAxis.sThumbRX >= -22000)
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputAxis, 4,
                                           L"XInput Right -X"};
                if (currentAxis.sThumbRX > 22000 && oldAxis.sThumbRX <= 22000)
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputAxis, 5,
                                           L"XInput Right +X"};
                if (currentAxis.sThumbRY < -22000 && oldAxis.sThumbRY >= -22000)
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputAxis, 6,
                                           L"XInput Right -Y"};
                if (currentAxis.sThumbRY > 22000 && oldAxis.sThumbRY <= 22000)
                    return CapturedBinding{static_cast<std::uint8_t>(pad), GamepadBindingType::XInputAxis, 7,
                                           L"XInput Right +Y"};
            }
        }
        return std::nullopt;
    }

    std::optional<CapturedBinding> FindNewDirectInput(const std::array<DirectSample, kMaxDevices>& now,
                                                      GameAction action) const {
        for (std::size_t pad = 0; pad < now.size(); ++pad) {
            if (!now[pad].connected || !previousDirect_[pad].connected) continue;
            for (std::uint8_t button = 0; button < 32; ++button) {
                if ((now[pad].state.buttons[button] & 0x80) &&
                    !(previousDirect_[pad].state.buttons[button] & 0x80)) {
                    wchar_t label[80]{};
                    swprintf_s(label, L"DirectInput %u Button %u", static_cast<unsigned>(pad + 1),
                               static_cast<unsigned>(button + 1));
                    return CapturedBinding{static_cast<std::uint8_t>(pad + 4),
                        GamepadBindingType::DirectInputButton, button, label};
                }
            }
            if (!IsDirectionAction(action)) continue;
            const DWORD beforePov = PovDirections(previousDirect_[pad].state.pov);
            const DWORD currentPov = PovDirections(now[pad].state.pov);
            constexpr DWORD povBits[] = {kGamepadUp, kGamepadRight, kGamepadDown, kGamepadLeft};
            constexpr const wchar_t* povNames[] = {L"D-Pad Up", L"D-Pad Right", L"D-Pad Down", L"D-Pad Left"};
            for (std::uint8_t direction = 0; direction < 4; ++direction) {
                if ((currentPov & povBits[direction]) && !(beforePov & povBits[direction])) {
                    wchar_t label[80]{};
                    swprintf_s(label, L"DirectInput %u %s", static_cast<unsigned>(pad + 1), povNames[direction]);
                    return CapturedBinding{static_cast<std::uint8_t>(pad + 4),
                        GamepadBindingType::DirectInputPov, direction, label};
                }
            }
            const LONG oldX = AxisRange(previousDirect_[pad].state.x);
            const LONG oldY = AxisRange(previousDirect_[pad].state.y);
            const LONG newX = AxisRange(now[pad].state.x);
            const LONG newY = AxisRange(now[pad].state.y);
            struct AxisChoice { bool active, previous; std::uint8_t code; const wchar_t* name; };
            const AxisChoice axes[] = {
                {newX < -630, oldX < -630, 0, L"Axis -X"},
                {newX > 630, oldX > 630, 1, L"Axis +X"},
                {newY < -630, oldY < -630, 2, L"Axis -Y"},
                {newY > 630, oldY > 630, 3, L"Axis +Y"}
            };
            for (const auto& axis : axes) if (axis.active && !axis.previous) {
                wchar_t label[80]{};
                swprintf_s(label, L"DirectInput %u %s", static_cast<unsigned>(pad + 1), axis.name);
                return CapturedBinding{static_cast<std::uint8_t>(pad + 4),
                    GamepadBindingType::DirectInputAxis, axis.code, label};
            }
        }
        return std::nullopt;
    }

    void BuildFormat() {
        objects_[0] = {&AxisXId(), static_cast<DWORD>(offsetof(DirectState, x)),
                       DIDFT_ABSAXIS | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0};
        objects_[1] = {&AxisYId(), static_cast<DWORD>(offsetof(DirectState, y)),
                       DIDFT_ABSAXIS | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0};
        objects_[2] = {&PovId(), static_cast<DWORD>(offsetof(DirectState, pov)),
                       DIDFT_POV | DIDFT_MAKEINSTANCE(0) | DIDFT_OPTIONAL, 0};
        for (DWORD button = 0; button < 32; ++button)
            objects_[3 + button] = {&ButtonId(),
                static_cast<DWORD>(offsetof(DirectState, buttons) + button),
                DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(button) | DIDFT_OPTIONAL, 0};
        format_.dwSize = sizeof(format_);
        format_.dwFlags = DIDF_ABSAXIS;
        format_.dwDataSize = sizeof(DirectState);
        format_.dwNumObjs = static_cast<DWORD>(objects_.size());
        format_.rgodf = objects_.data();
    }

    static BOOL CALLBACK Enumerate(const DIDEVICEINSTANCEA* instance, VOID* context) {
        auto* self = static_cast<ControllerCapture*>(context);
        if (!self || !instance || self->devices_.size() >= kMaxDevices) return DIENUM_STOP;
        std::string name(instance->tszInstanceName);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        if (name.find("XINPUT") != std::string::npos) return DIENUM_CONTINUE;
        IDirectInputDevice8A* device = nullptr;
        if (FAILED(self->input_->CreateDevice(instance->guidInstance, &device, nullptr)) || !device)
            return DIENUM_CONTINUE;
        if (FAILED(device->SetDataFormat(&self->format_)) ||
            FAILED(device->SetCooperativeLevel(self->window_, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE))) {
            device->Release();
            return DIENUM_CONTINUE;
        }
        DIPROPRANGE range{};
        range.diph.dwSize = sizeof(range);
        range.diph.dwHeaderSize = sizeof(range.diph);
        range.diph.dwObj = static_cast<DWORD>(offsetof(DirectState, x));
        range.diph.dwHow = DIPH_BYOFFSET;
        range.lMin = -1000;
        range.lMax = 1000;
        (void)device->SetProperty(DIPROP_RANGE, &range.diph);
        range.diph.dwObj = static_cast<DWORD>(offsetof(DirectState, y));
        (void)device->SetProperty(DIPROP_RANGE, &range.diph);
        (void)device->Acquire();
        self->devices_.push_back({device});
        return self->devices_.size() < kMaxDevices ? DIENUM_CONTINUE : DIENUM_STOP;
    }
};

void SetBindingButtonText(HWND dialog, const KeyMapping& mapping, int player, int action) {
    const auto gameAction = static_cast<GameAction>(action);
    const auto& binding = mapping.players[static_cast<std::size_t>(player)].actions[static_cast<std::size_t>(action)];
    static constexpr const wchar_t* actionNames[] = {
        L"U: ", L"D: ", L"L: ", L"R: ",
        L"Back: ", L"Fire: ", L"Start: ", L"Jump: "
    };
    const auto assigned = BindingLabel(binding, gameAction);
    const auto label = action < 4 ? std::wstring(actionNames[action]) + assigned : assigned;
    SetDlgItemTextW(dialog, IDC_KEY_BINDING_BASE + player * static_cast<int>(kActionCount) + action,
                    label.c_str());
}

void LayoutMappingDialog(HWND dialog) {
    const HDC screen = GetDC(dialog);
    const double scale = GetDeviceCaps(screen, LOGPIXELSY) / 96.0;
    ReleaseDC(dialog, screen);
    const auto px = [scale](int value) { return static_cast<int>(value * scale + 0.5); };
    const struct Place { int id, x, y, width, height; } places[] = {
        {IDC_KEY_MAPPING_P1_LABEL, 8, 7, 500, 12},
        {IDC_KEY_BINDING_BASE + 0, 66, 24, 104, 22},
        {IDC_KEY_BINDING_BASE + 2, 8, 51, 104, 22},
        {IDC_KEY_BINDING_BASE + 3, 124, 51, 104, 22},
        {IDC_KEY_BINDING_BASE + 1, 66, 78, 104, 22},
        {IDC_KEY_BINDING_BASE + 6, 278, 24, 128, 22},
        {IDC_KEY_BINDING_BASE + 4, 278, 51, 128, 22},
        {IDC_KEY_BINDING_BASE + 5, 278, 78, 128, 22},
        {IDC_KEY_BINDING_BASE + 7, 278, 105, 128, 22},
        {IDC_KEY_ACTION_LABEL_BASE + 2, 412, 29, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 0, 412, 56, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 1, 412, 83, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 3, 412, 110, 86, 12},
        {IDC_KEY_MAPPING_P2_LABEL, 8, 135, 500, 12},
        {IDC_KEY_BINDING_BASE + 8, 66, 152, 104, 22},
        {IDC_KEY_BINDING_BASE + 10, 8, 179, 104, 22},
        {IDC_KEY_BINDING_BASE + 11, 124, 179, 104, 22},
        {IDC_KEY_BINDING_BASE + 9, 66, 206, 104, 22},
        {IDC_KEY_BINDING_BASE + 14, 278, 152, 128, 22},
        {IDC_KEY_BINDING_BASE + 12, 278, 179, 128, 22},
        {IDC_KEY_BINDING_BASE + 13, 278, 206, 128, 22},
        {IDC_KEY_BINDING_BASE + 15, 278, 233, 128, 22},
        {IDC_KEY_ACTION_LABEL_BASE + 6, 412, 157, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 4, 412, 184, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 5, 412, 211, 86, 12},
        {IDC_KEY_ACTION_LABEL_BASE + 7, 412, 238, 86, 12},
        {IDC_KEY_MAPPING_STATUS, 8, 264, 330, 16},
        {IDC_KEY_MAPPING_SAVE, 354, 260, 80, 20},
        {IDC_KEY_MAPPING_ABORT, 442, 260, 80, 20}
    };
    for (const auto& place : places)
        SetWindowPos(GetDlgItem(dialog, place.id), nullptr, px(place.x), px(place.y),
                     px(place.width), px(place.height), SWP_NOZORDER | SWP_NOACTIVATE);
    RECT frame{0, 0, px(540), px(290)};
    if (AdjustWindowRectEx(&frame, static_cast<DWORD>(GetWindowLongPtrW(dialog, GWL_STYLE)), FALSE,
                          static_cast<DWORD>(GetWindowLongPtrW(dialog, GWL_EXSTYLE)))) {
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const int width = frame.right - frame.left, height = frame.bottom - frame.top;
        SetWindowPos(dialog, nullptr, work.left + (work.right - work.left - width) / 2,
                     work.top + (work.bottom - work.top - height) / 2, width, height,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    const auto module = GetModuleHandleW(nullptr);
    const auto smallIcon = static_cast<HICON>(LoadImageW(module, MAKEINTRESOURCEW(IDI_MAGEBROS), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
    const auto largeIcon = static_cast<HICON>(LoadImageW(module, MAKEINTRESOURCEW(IDI_MAGEBROS), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
    SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
}

INT_PTR CALLBACK MappingDialogProcedure(HWND dialog, UINT message, WPARAM w, LPARAM l) {
    auto* state = reinterpret_cast<CaptureState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        state = reinterpret_cast<CaptureState*>(l);
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        state->dialog=dialog;
        activeCaptureState=state;
        state->keyboardHook=SetWindowsHookExW(WH_KEYBOARD_LL,CaptureKeyboardProc,
                                               GetModuleHandleW(nullptr),0);
        state->controllers = new ControllerCapture(dialog);
        LayoutMappingDialog(dialog);
        for (int player = 0; player < 2; ++player)
            for (int action = 0; action < static_cast<int>(kActionCount); ++action)
                SetBindingButtonText(dialog, state->edited, player, action);
        SetDlgItemTextW(dialog, IDC_KEY_MAPPING_STATUS,
            L"Click a box, then press a key or controller button.");
        SetTimer(dialog, kCaptureTimer, 16, nullptr);
        return TRUE;
    }
    if (!state) return FALSE;
    if (message == WM_TIMER && w == kCaptureTimer && state->waitingPlayer >= 0) {
        if(!state->keyboardCapturePending&&GetForegroundWindow()==dialog){
            if(const auto scan=PollKeyboardFallback(*state)){
                state->pendingKeyboardScan=*scan;
                state->keyboardCapturePending=true;
            }
        }
        if(state->keyboardCapturePending){
            auto& binding=state->edited.players[static_cast<std::size_t>(state->waitingPlayer)]
                              .actions[static_cast<std::size_t>(state->waitingAction)];
            binding.keyboardScan=state->pendingKeyboardScan;
            binding.gamepadType=GamepadBindingType::None;
            binding.gamepadCode=0;
            state->keyboardCapturePending=false;
            SetBindingButtonText(dialog,state->edited,state->waitingPlayer,state->waitingAction);
            SetDlgItemTextW(dialog,IDC_KEY_MAPPING_STATUS,L"Keyboard key assigned.");
            state->waitingPlayer=state->waitingAction=-1;
            return TRUE;
        }
        const auto action = static_cast<GameAction>(state->waitingAction);
        if (auto captured = state->controllers->Poll(action)) {
            auto& player = state->edited.players[static_cast<std::size_t>(state->waitingPlayer)];
            auto& binding = player.actions[static_cast<std::size_t>(state->waitingAction)];
            player.controllerSlot = captured->controllerSlot;
            binding.keyboardScan=0xff;
            binding.gamepadType = captured->type;
            binding.gamepadCode = captured->code;
            SetBindingButtonText(dialog, state->edited, state->waitingPlayer, state->waitingAction);
            SetDlgItemTextW(dialog, IDC_KEY_MAPPING_STATUS, captured->label.c_str());
            state->waitingPlayer = state->waitingAction = -1;
        }
        return TRUE;
    }
    if (message == WM_CLOSE) {
        EndDialog(dialog, IDC_KEY_MAPPING_ABORT);
        return TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    const int command = LOWORD(w);
    if (command >= IDC_KEY_BINDING_BASE && command < IDC_KEY_BINDING_BASE + 16) {
        const int index = command - IDC_KEY_BINDING_BASE;
        state->waitingPlayer = index / static_cast<int>(kActionCount);
        state->waitingAction = index % static_cast<int>(kActionCount);
        state->keyboardCapturePending=false;
        SeedKeyboardFallback(*state);
        SetDlgItemTextW(dialog, command, L"Press a key / button...");
        SetDlgItemTextW(dialog, IDC_KEY_MAPPING_STATUS, L"Waiting for keyboard or gamepad input...");
        state->controllers->Poll(static_cast<GameAction>(state->waitingAction));
        return TRUE;
    }
    if (command == IDC_KEY_MAPPING_SAVE) {
        if (!state->persist(state->edited)) {
            MessageBoxW(dialog, L"The key mapping could not be saved.",
                        L"Mage Bros. - Key Mapping", MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        EndDialog(dialog, IDC_KEY_MAPPING_SAVE);
        return TRUE;
    }
    if (command == IDC_KEY_MAPPING_ABORT || command == IDCANCEL) {
        EndDialog(dialog, IDC_KEY_MAPPING_ABORT);
        return TRUE;
    }
    return FALSE;
}

} // namespace

bool ShowKeyMappingDialog(HINSTANCE instance, HWND owner, KeyMapping& mapping,
                          const std::function<bool(const KeyMapping&)>& persist) {
    KeyMapping edited = NormalizeKeyMapping(mapping);
    CaptureState state{edited, persist};
    const auto result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_VULKAN_KEY_MAPPING), owner,
        MappingDialogProcedure, reinterpret_cast<LPARAM>(&state));
    if(state.keyboardHook){UnhookWindowsHookEx(state.keyboardHook);state.keyboardHook=nullptr;}
    if(activeCaptureState==&state)activeCaptureState=nullptr;
    if (state.controllers) {
        delete state.controllers;
        state.controllers = nullptr;
    }
    if (result != IDC_KEY_MAPPING_SAVE) return false;
    mapping = state.edited;
    return true;
}

} // namespace magebros::vulkan
