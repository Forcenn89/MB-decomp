#pragma once
#include "recovered_application.hpp"

#ifdef MAGEBROS_ANALYSIS_TEST
struct IDirectInput7A;
struct IDirectInputDevice7A;
struct DIDATAFORMAT;
struct DIJOYSTATE {
    LONG lX, lY, lZ, lRx, lRy, lRz;
    LONG rglSlider[2];
    DWORD rgdwPOV[4];
    BYTE rgbButtons[32];
};
static_assert(sizeof(DIJOYSTATE) == 80, "DirectInput 7 joystick state layout");
struct DIDEVICEINSTANCEA {
    DWORD dwSize;
    GUID guidInstance;
};
struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; };
struct DIPROPDWORD { DIPROPHEADER diph; DWORD dwData; };
struct DIPROPRANGE { DIPROPHEADER diph; LONG lMin, lMax; };
extern const GUID IID_IDirectInput7A;
extern const GUID IID_IDirectInputDevice7A;
extern const GUID GUID_SysKeyboard;
extern const DIDATAFORMAT c_dfDIKeyboard;
extern const DIDATAFORMAT c_dfDIJoystick;
HRESULT DirectInputCreateEx(HINSTANCE, DWORD, const GUID&, void**, void*);
#else
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0700
#endif
#include <dinput.h>
#endif

// The game reads only the four leading DWORDs from each buffered event.
struct JDIKeyboardEvent {
    DWORD offset;
    DWORD data;
    DWORD timestamp;
    DWORD sequence;
};
static_assert(sizeof(JDIKeyboardEvent) == 16, "observed DirectInput event size");

struct JINPUTSTATE {
    BYTE keyState[256];
    DIJOYSTATE joyState[4];
};
static_assert(sizeof(JINPUTSTATE) == 576, "PDB JINPUTSTATE");

