#include "recovered_application.hpp"

// Direct field accessors; original addresses are recorded alongside signatures.
void XApplication::SetState(STATE value) { state = value; }                 // 0x00426af0
void XApplication::SetBackgroundColor(DWORD value) { backgroundColor = value; } // 0x00426b10
JDInput* XApplication::GetDInput() const { return dinput; }                 // 0x00426b60
JMidiList* XApplication::GetMidiList() const { return midiList; }            // 0x00426b80
JSoundList* XApplication::GetSoundList() const { return soundList; }         // 0x00426ba0
JSurfaceList* XApplication::GetSurfaceList() const { return surfaceList; }   // 0x00426bc0
JModelList* XApplication::GetModelList() const { return modelList; }         // 0x00426be0
XStatusDisplay* XApplication::GetStatusDisplay() const { return statusDisplay; } // 0x00426c00
XLevelStatus& XApplication::GetLevelStatus() { return saveData.levelStatus; } // 0x00426c20
