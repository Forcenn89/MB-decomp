#include "recovered_services.hpp"
#include "recovered_map.hpp"
#include "recovered_settings.hpp"

namespace recovered_dinput_detail {
// Original PE storage: 0x004d6c0c, 0x004d6c10 and 0x004d6c14.
HWND enumeration_window = nullptr;
BYTE joystick_count = 0;
IDirectInputDevice7A* enumerated_joysticks[4] = {};

template<class Result, class... Args>
Result call(void* instance, unsigned int methodIndex, Args... args) {
    void** vtable = *reinterpret_cast<void***>(instance);
    using Method = Result (WINAPI *)(void*, Args...);
    return reinterpret_cast<Method>(vtable[methodIndex])(instance, args...);
}

constexpr unsigned int kIUnknownRelease = 2;
constexpr unsigned int kInputCreateDeviceEx = 9;
constexpr unsigned int kInputEnumDevices = 4;
constexpr unsigned int kDeviceGetCapabilities = 3;
constexpr unsigned int kDeviceGetProperty = 5;
constexpr unsigned int kDeviceSetProperty = 6;
constexpr unsigned int kDeviceAcquire = 7;
constexpr unsigned int kDeviceUnacquire = 8;
constexpr unsigned int kDeviceGetState = 9;
constexpr unsigned int kDeviceGetData = 10;
constexpr unsigned int kDeviceSetFormat = 11;
constexpr unsigned int kDeviceSetCooperativeLevel = 13;
constexpr unsigned int kDevicePoll = 25;

constexpr HRESULT kInputLost = static_cast<HRESULT>(0x8007001eu);
constexpr HRESULT kNotAcquired = static_cast<HRESULT>(0x8007000cu);

using DirectInputCreateExProc = HRESULT (WINAPI *)(
    HINSTANCE, DWORD, const GUID&, void**, void*);

inline HRESULT createDirectInput7(HINSTANCE instance, DWORD version,
                                  const GUID& interfaceId, void** result,
                                  void* outer) {
#ifdef MAGEBROS_ANALYSIS_TEST
    return DirectInputCreateEx(instance, version, interfaceId, result, outer);
#else
    // The legacy DirectInput import library is not present in some SDK installs.
    // Keep dinput.dll loaded because the returned COM vtables point into it.
    static HMODULE module = LoadLibraryA("dinput.dll");
    if (!module) {
        DWORD error = GetLastError();
        if (error == ERROR_SUCCESS) error = ERROR_MOD_NOT_FOUND;
        return HRESULT_FROM_WIN32(error);
    }

    const auto create = reinterpret_cast<DirectInputCreateExProc>(
        GetProcAddress(module, "DirectInputCreateEx"));
    if (!create) return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    return create(instance, version, interfaceId, result, outer);
#endif
}

inline bool needsAcquire(HRESULT result) {
    return result == kInputLost || result == kNotAcquired;
}

inline HRESULT release(IDirectInputDevice7A* device) {
    return call<HRESULT>(device, kIUnknownRelease);
}
inline HRESULT acquire(IDirectInputDevice7A* device) {
    return call<HRESULT>(device, kDeviceAcquire);
}
inline HRESULT unacquire(IDirectInputDevice7A* device) {
    return call<HRESULT>(device, kDeviceUnacquire);
}
inline HRESULT getState(IDirectInputDevice7A* device, DWORD size, void* state) {
    return call<HRESULT>(device, kDeviceGetState, size, state);
}
inline HRESULT getData(IDirectInputDevice7A* device, DWORD size,
                       JDIKeyboardEvent* events, DWORD* count, DWORD flags) {
    return call<HRESULT>(device, kDeviceGetData, size, events, count, flags);
}
inline HRESULT setFormat(IDirectInputDevice7A* device, const DIDATAFORMAT* format) {
    return call<HRESULT>(device, kDeviceSetFormat, format);
}
inline HRESULT setCooperativeLevel(IDirectInputDevice7A* device, HWND window, DWORD flags) {
    return call<HRESULT>(device, kDeviceSetCooperativeLevel, window, flags);
}
inline HRESULT setProperty(IDirectInputDevice7A* device, DWORD property,
                           const DIPROPHEADER* header) {
    const GUID* propertyAddress = reinterpret_cast<const GUID*>(
        static_cast<INT_PTR>(property));
    return call<HRESULT>(device, kDeviceSetProperty, propertyAddress, header);
}
inline HRESULT poll(IDirectInputDevice7A* device) {
    return call<HRESULT>(device, kDevicePoll);
}
inline HRESULT createDevice(IDirectInput7A* input, const GUID* deviceGuid,
                            IDirectInputDevice7A** device) {
    return call<HRESULT>(input, kInputCreateDeviceEx, deviceGuid,
                         &IID_IDirectInputDevice7A,
                         reinterpret_cast<void**>(device), nullptr);
}
} // namespace recovered_dinput_detail

using namespace recovered_dinput_detail;

JDInput::JDInput(HWND window) : hWind(window), lpInput(nullptr), lpKeyboard(nullptr),
    lpJoystick{}, inputState1{}, inputState2{}, acquireKeyboard(1), acquireJoystick(1) {
    enumeration_window = window;
    joystick_count = 0;
    for (int i = 0; i < 4; ++i) enumerated_joysticks[i] = nullptr;
}

JDInput::~JDInput() { Destroy(); }

int JDInput::Create() {
    const LONG instance = GetWindowLongA(hWind, -6);
    const HRESULT result = createDirectInput7(
        reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(instance)),
        0x0700, IID_IDirectInput7A,
        reinterpret_cast<void**>(&lpInput), nullptr);
    if (result < 0) return 0;
    if (!_CreateKeyboard()) return 0;
    (void)_CreateJoystick();
    return 1;
}

void JDInput::Destroy() {
    SetAcquireJoystick(FALSE);
    SetAcquireKeyboard(FALSE);
    for (int i = 0; i < 4; ++i) {
        if (lpJoystick[i]) {
            (void)release(lpJoystick[i]);
            lpJoystick[i] = nullptr;
        }
    }
    if (lpKeyboard) {
        (void)release(lpKeyboard);
        lpKeyboard = nullptr;
    }
    if (lpInput) {
        (void)call<HRESULT>(lpInput, kIUnknownRelease);
        lpInput = nullptr;
    }
}

void JDInput::UpdateInputState() {
    auto* previous = reinterpret_cast<BYTE*>(&inputState2);
    const auto* current = reinterpret_cast<const BYTE*>(&inputState1);
    auto* next = reinterpret_cast<BYTE*>(&inputState1);
    for (unsigned int i = 0; i < sizeof(inputState1); ++i) {
        previous[i] = current[i];
        next[i] = 0;
    }

    if (lpKeyboard) {
        HRESULT result = getState(lpKeyboard, 0x100, inputState1.keyState);
        if (result < 0 && acquireKeyboard && needsAcquire(result)) {
            (void)acquire(lpKeyboard);
            (void)getState(lpKeyboard, 0x100, inputState1.keyState);
        }
    }

    for (int i = 0; i < 4; ++i) {
        IDirectInputDevice7A* device = lpJoystick[i];
        if (!device) continue;
        HRESULT result = poll(device);
        if (result < 0) {
            if (acquireJoystick && needsAcquire(result)) {
                (void)acquire(device);
                (void)getState(device, 0x50, &inputState1.joyState[i]);
            }
            continue;
        }
        result = getState(device, 0x50, &inputState1.joyState[i]);
        if (result < 0 && acquireJoystick && needsAcquire(result)) {
            (void)acquire(device);
            (void)getState(device, 0x50, &inputState1.joyState[i]);
        }
    }
}

void JDInput::SetAcquireKeyboard(BOOL acquireFlag) {
    acquireKeyboard = acquireFlag;
    if (!lpKeyboard) return;
    if (acquireKeyboard) (void)acquire(lpKeyboard);
    else (void)unacquire(lpKeyboard);
}

int JDInput::GetKeyboardState(int keyNo) {
    if (!lpKeyboard) return 0;
    return inputState1.keyState[keyNo] & 0x80;
}

int JDInput::GetKeyboardPressed(int keyNo) {
    if (!lpKeyboard) return 0;
    if ((inputState2.keyState[keyNo] & 0x80) != 0) return 0;
    return (inputState1.keyState[keyNo] & 0x80) != 0;
}

int JDInput::GetKeyboardReleased(int keyNo) {
    if (!lpKeyboard) return 0;
    if ((inputState2.keyState[keyNo] & 0x80) == 0) return 0;
    return (inputState1.keyState[keyNo] & 0x80) == 0;
}

void JDInput::GetKeyboardBuffer(JString& inputText) {
    if (!lpKeyboard) return;

    DWORD count = 0xffffffffu;
    HRESULT result = getData(lpKeyboard, sizeof(JDIKeyboardEvent), nullptr, &count, 1);
    if (result < 0) {
        if (acquireKeyboard && result == kInputLost) (void)acquire(lpKeyboard);
        return;
    }

    JDIKeyboardEvent* events = new JDIKeyboardEvent[count];
    result = getData(lpKeyboard, sizeof(JDIKeyboardEvent), events, &count, 0);
    if (result < 0 && acquireKeyboard && result == kInputLost) {
        (void)acquire(lpKeyboard);
        delete[] events;
        return;
    }

    JString empty("");
    inputText = empty;
    for (DWORD i = 0; i < count; ++i) {
        if ((events[i].data & 0x80) == 0) continue;
        const char character = ConvertKeyCodeToAscii(events[i].offset);
        if (!character) continue;
        inputText += character;
        if (inputText.Length() >= 16) break;
    }
    delete[] events;
}

void JDInput::ClearKeyboardBuffer() {
    if (!lpKeyboard) return;
    for (int i = 0; i < 10; ++i) {
        JString ignored;
        GetKeyboardBuffer(ignored);
    }
}

void JDInput::SetAcquireJoystick(BOOL acquireFlag) {
    acquireJoystick = acquireFlag;
    for (int i = 0; i < 4; ++i) {
        if (!lpJoystick[i]) continue;
        if (acquireJoystick) (void)acquire(lpJoystick[i]);
        else (void)unacquire(lpJoystick[i]);
    }
}

int JDInput::GetJoyButtonState(int joyNo, int buttonNo) {
    if (!lpJoystick[joyNo]) return 0;
    return inputState1.joyState[joyNo].rgbButtons[buttonNo] & 0x80;
}

int JDInput::GetJoyButtonPressed(int joyNo, int buttonNo) {
    if (!lpJoystick[joyNo]) return 0;
    if ((inputState2.joyState[joyNo].rgbButtons[buttonNo] & 0x80) != 0) return 0;
    return (inputState1.joyState[joyNo].rgbButtons[buttonNo] & 0x80) != 0;
}

int JDInput::GetJoyButtonReleased(int joyNo, int buttonNo) {
    if (!lpJoystick[joyNo]) return 0;
    if ((inputState2.joyState[joyNo].rgbButtons[buttonNo] & 0x80) == 0) return 0;
    return (inputState1.joyState[joyNo].rgbButtons[buttonNo] & 0x80) == 0;
}

int JDInput::GetJoyDirState(int joyNo, int joyDir) {
    if (!lpJoystick[joyNo]) return 0;
    const DIJOYSTATE& state = inputState1.joyState[joyNo];
    switch (joyDir) {
    case 0: return state.lY < -800;
    case 1: return state.lX > 800;
    case 2: return state.lY > 800;
    case 3: return state.lX < -800;
    default: return 0;
    }
}

int JDInput::_GetJoyDirStatePrev(int joyNo, int joyDir) {
    if (!lpJoystick[joyNo]) return 0;
    const DIJOYSTATE& state = inputState2.joyState[joyNo];
    switch (joyDir) {
    case 0: return state.lY < -800;
    case 1: return state.lX > 800;
    case 2: return state.lY > 800;
    case 3: return state.lX < -800;
    default: return 0;
    }
}

int JDInput::GetJoyDirPressed(int joyNo, int joyDir) {
    if (!lpJoystick[joyNo]) return 0;
    if (_GetJoyDirStatePrev(joyNo, joyDir)) return 0;
    return GetJoyDirState(joyNo, joyDir);
}

int JDInput::GetJoyDirReleased(int joyNo, int joyDir) {
    if (!lpJoystick[joyNo]) return 0;
    if (!_GetJoyDirStatePrev(joyNo, joyDir)) return 0;
    return !GetJoyDirState(joyNo, joyDir);
}

float JDInput::GetJoyDirValueX(int joyNo) {
    return static_cast<float>(inputState2.joyState[joyNo].lX) / 1000.0f;
}

float JDInput::GetJoyDirValueY(int joyNo) {
    return static_cast<float>(inputState2.joyState[joyNo].lY) / 1000.0f;
}

int JDInput::_CreateKeyboard() {
    if (createDevice(lpInput, &GUID_SysKeyboard, &lpKeyboard) < 0) return 0;
    if (setFormat(lpKeyboard, &c_dfDIKeyboard) < 0) return 0;
    if (setCooperativeLevel(lpKeyboard, hWind, 6) < 0) return 0;

    DIPROPDWORD bufferSize{};
    bufferSize.diph.dwSize = sizeof(bufferSize);
    bufferSize.diph.dwHeaderSize = sizeof(bufferSize.diph);
    bufferSize.diph.dwObj = 0;
    bufferSize.diph.dwHow = 0;
    bufferSize.dwData = 0x100;
    (void)setProperty(lpKeyboard, 1, &bufferSize.diph);

    if (acquireKeyboard) (void)acquire(lpKeyboard);
    return 1;
}

int JDInput::_CreateJoystick() {
    using EnumProc = BOOL (CALLBACK *)(const DIDEVICEINSTANCEA*, void*);
    HRESULT result = call<HRESULT>(lpInput, kInputEnumDevices, 4,
                                   static_cast<EnumProc>(EnumJoysticksCallback),
                                   this, 1);
    if (result < 0) return 0;
    for (int i = 0; i < joystick_count && i < 4; ++i) {
        lpJoystick[i] = enumerated_joysticks[i];
        if (acquireJoystick && lpJoystick[i]) (void)acquire(lpJoystick[i]);
    }
    return 1;
}

BOOL CALLBACK EnumJoysticksCallback(const DIDEVICEINSTANCEA* instance, void* context) {
    auto* input = static_cast<JDInput*>(context);
    IDirectInputDevice7A* device = nullptr;
    if (createDevice(input->lpInput, &instance->guidInstance, &device) < 0) return TRUE;
    if (setFormat(device, &c_dfDIJoystick) < 0) {
        (void)release(device);
        return TRUE;
    }
    if (setCooperativeLevel(device, enumeration_window, 5) < 0) {
        (void)release(device);
        return TRUE;
    }

    DIPROPRANGE range{};
    range.diph.dwSize = sizeof(range);
    range.diph.dwHeaderSize = sizeof(range.diph);
    range.diph.dwObj = 1;
    range.diph.dwHow = 1;
    range.lMin = -1000;
    range.lMax = 1000;
    if (setProperty(device, 4, &range.diph) < 0) {
        (void)release(device);
        return TRUE;
    }
    range.diph.dwObj = 4;
    if (setProperty(device, 4, &range.diph) < 0) {
        (void)release(device);
        return TRUE;
    }

    DIPROPDWORD deadZone{};
    deadZone.diph.dwSize = sizeof(deadZone);
    deadZone.diph.dwHeaderSize = sizeof(deadZone.diph);
    deadZone.diph.dwObj = 0;
    deadZone.diph.dwHow = 1;
    deadZone.dwData = 0x190;
    if (setProperty(device, 5, &deadZone.diph) < 0) {
        (void)release(device);
        return TRUE;
    }

    enumerated_joysticks[joystick_count] = device;
    ++joystick_count;
    return joystick_count < 4 ? TRUE : FALSE;
}

char ConvertKeyCodeToAscii(DWORD keyCode) {
    switch (keyCode) {
    case 0x02: case 0x47: return '1';
    case 0x03: case 0x48: return '2';
    case 0x04: case 0x49: return '3';
    case 0x05: return '4';
    case 0x06: return '5';
    case 0x07: return '6';
    case 0x08: return '7';
    case 0x09: return '8';
    case 0x0a: return '9';
    case 0x0b: case 0x52: return '0';
    case 0x0c: case 0x4a: return '-';
    case 0x0e: case 0xcb: return '\b';
    case 0x10: return 'Q'; case 0x11: return 'W'; case 0x12: return 'E';
    case 0x13: return 'R'; case 0x14: return 'T'; case 0x15: return 'Y';
    case 0x16: return 'U'; case 0x17: return 'I'; case 0x18: return 'O';
    case 0x19: return 'P'; case 0x1c: case 0x9c: return '\n';
    case 0x1e: return 'A'; case 0x1f: return 'S'; case 0x20: return 'D';
    case 0x21: return 'F'; case 0x22: return 'G'; case 0x23: return 'H';
    case 0x24: return 'J'; case 0x25: return 'K'; case 0x26: return 'L';
    case 0x2c: return 'Z'; case 0x2d: return 'X'; case 0x2e: return 'C';
    case 0x2f: return 'V'; case 0x30: return 'B'; case 0x31: return 'N';
    case 0x32: return 'M'; case 0x34: case 0x53: return '.';
    case 0x39: return ' ';
    case 0x4b: return '4'; case 0x4c: return '5'; case 0x4d: return '6';
    case 0x4f: return '1'; case 0x50: return '2'; case 0x51: return '3';
    case 0x9d: return '\b';
    default: return 0;
    }
}

int CheckButtonPressed(JDInput* input) {
    const bool joystickEnabled = RegInfo_GetDisableJoystick() == 0;
    constexpr int keys[] = {0x9c, 0x1c, 0x2a, 0x36, 0x1d, 0x9d};
    for (int key : keys) if (input->GetKeyboardPressed(key)) return 1;
    if (joystickEnabled) {
        for (int joy = 0; joy < 2; ++joy)
            for (int button = 0; button < 2; ++button)
                if (input->GetJoyButtonPressed(joy, button)) return 1;
    }
    return 0;
}

static int checkDirectionPressed(JDInput* input, int keyA, int keyB, int direction) {
    const bool joystickEnabled = RegInfo_GetDisableJoystick() == 0;
    if (input->GetKeyboardPressed(keyA) || input->GetKeyboardPressed(keyB)) return 1;
    if (!joystickEnabled) return 0;
    return input->GetJoyDirPressed(0, direction) || input->GetJoyDirPressed(1, direction);
}

int CheckUpPressed(JDInput* input) { return checkDirectionPressed(input, 0xc8, 0x11, 0); }
int CheckDownPressed(JDInput* input) { return checkDirectionPressed(input, 0xd0, 0x1f, 2); }
int CheckLeftPressed(JDInput* input) { return checkDirectionPressed(input, 0xcb, 0x1e, 3); }
int CheckRightPressed(JDInput* input) { return checkDirectionPressed(input, 0xcd, 0x20, 1); }

