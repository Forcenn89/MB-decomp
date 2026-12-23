#pragma once
#include "recovered_services.hpp"

HRESULT CALLBACK ModeEnumCallback(DDSURFACEDESC2*,void*);
HRESULT CALLBACK DeviceEnumCallback(char*,char*,D3DDEVICEDESC7*,void*);
BOOL CALLBACK DriverEnumCallback(GUID*,char*,char*,void*,HMONITOR);
int SortModesCallback(const void*,const void*);

// Original global names and values, placed in a namespace to avoid collisions.
// PDB/PE addresses are recorded in analysis/window_enumeration_evidence.json.
namespace recovered_enumeration_detail {
extern HRESULT (*g_fnAppConfirmFn)(DDCAPS*,D3DDEVICEDESC7*);
extern DWORD g_dwNumDevicesEnumerated,g_dwNumDevices;
extern D3DEnum_DeviceInfo g_pDeviceList[20];
}
