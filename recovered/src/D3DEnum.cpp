#include "recovered_enumeration.hpp"

#ifdef MAGEBROS_ANALYSIS_TEST
#include <cstring>
#ifdef IsEqualGUID
#undef IsEqualGUID
#endif
bool operator==(const GUID& first, const GUID& second) {
    return std::memcmp(&first, &second, sizeof(GUID)) == 0;
}
int IsEqualGUID(const GUID& first, const GUID& second) {
    return std::memcmp(&first, &second, sizeof(GUID)) == 0 ? 1 : 0;
}
#endif
#include "recovered_guids.hpp"

// Avoid a modern SDK dependency for these two standard C runtime declarations.
extern "C" void* memcpy(void*,const void*,decltype(sizeof(0)));

namespace recovered_enumeration_detail {
HRESULT (*g_fnAppConfirmFn)(DDCAPS*,D3DDEVICEDESC7*)=nullptr;
DWORD g_dwNumDevicesEnumerated=0,g_dwNumDevices=0;
D3DEnum_DeviceInfo g_pDeviceList[20]{};
}
using namespace recovered_enumeration_detail;

static bool equal_guid(const GUID& a,const GUID& b){
    const BYTE* x=reinterpret_cast<const BYTE*>(&a);
    const BYTE* y=reinterpret_cast<const BYTE*>(&b);
    for(int i=0;i<16;++i)if(x[i]!=y[i])return false;
    return true;
}

// Original 0x004113a0. Counters are not reset by this function.
HRESULT D3DEnum_EnumerateDevices(HRESULT (*confirm)(DDCAPS*,D3DDEVICEDESC7*)){
    g_fnAppConfirmFn=confirm;
    DirectDrawEnumerateExA(DriverEnumCallback,nullptr,7);
    if(!g_dwNumDevicesEnumerated)return static_cast<HRESULT>(0x81000002u);
    if(!g_dwNumDevices)return static_cast<HRESULT>(0x81000003u);
    return S_OK;
}
// Original 0x004113e0. The EXE uses scalar delete for these trivial arrays.
// Retained here as observed; rejected-device allocations also remain unreleased
// in the original callback. These are recovery findings, not deliberate fixes.
void D3DEnum_FreeResources(){
    for(DWORD i=0;i<g_dwNumDevices;++i){
        if(g_pDeviceList[i].pddsdModes){delete g_pDeviceList[i].pddsdModes;g_pDeviceList[i].pddsdModes=nullptr;}
    }
}
// Original 0x00411450.
void D3DEnum_GetDevices(D3DEnum_DeviceInfo** devices,DWORD* count){
    if(devices)*devices=g_pDeviceList;
    if(count)*count=g_dwNumDevices;
}
// Original 0x00411480. Last eligible candidate in each category wins.
HRESULT D3DEnum_SelectDefaultDevice(D3DEnum_DeviceInfo** out,DWORD flags){
    if(!out)return static_cast<HRESULT>(0x80070057u);
    D3DEnum_DeviceInfo *tnl=nullptr,*hardware=nullptr,*software=nullptr,*reference=nullptr;
    for(DWORD i=0;i<g_dwNumDevices;++i){
        auto* device=&g_pDeviceList[i];
        if(!device->bDesktopCompatible)continue;
        if(device->bHardware){
            if(equal_guid(*device->pDeviceGUID,recovered_guids::memory_4000_device_b))tnl=device;
            else hardware=device;
        }else{
            if(equal_guid(*device->pDeviceGUID,recovered_guids::reference_device))reference=device;
            else software=device;
        }
    }
    if(!(flags&1u)&&tnl)*out=tnl;
    else if(!(flags&1u)&&hardware)*out=hardware;
    else if(software)*out=software;
    else if(reference)*out=reference;
    else return static_cast<HRESULT>(0x81000004u);
    (*out)->bWindowed=(flags&2u)?FALSE:TRUE;
    return S_OK;
}
// Original 0x00411620 / 0x00411660. The body is in D3DEnum_Dialog.cpp.
HRESULT D3DEnum_UserChangeDevice(D3DEnum_DeviceInfo** device){
    HWND parent=GetForegroundWindow();HINSTANCE module=GetModuleHandleA(nullptr);
    return DialogBoxParamA(module,MAKEINTRESOURCEA(144),parent,ChangeDeviceProc,
                           reinterpret_cast<LPARAM>(device))==1?S_OK:static_cast<HRESULT>(0x80004005u);
}
HRESULT D3DEnum_UserChangeDeviceOnDesktop(D3DEnum_DeviceInfo** device){
    HWND parent=GetDesktopWindow();HINSTANCE module=GetModuleHandleA(nullptr);
    return DialogBoxParamA(module,MAKEINTRESOURCEA(144),parent,ChangeDeviceProc,
                           reinterpret_cast<LPARAM>(device))==1?S_OK:static_cast<HRESULT>(0x80004005u);
}
// Original 0x004116a0. Unsigned comparisons, ascending width/height/bit depth.
int SortModesCallback(const void* left,const void* right){
    const auto& a=*static_cast<const DDSURFACEDESC2*>(left);
    const auto& b=*static_cast<const DDSURFACEDESC2*>(right);
    if(a.dwWidth<b.dwWidth)return -1;if(a.dwWidth>b.dwWidth)return 1;
    if(a.dwHeight<b.dwHeight)return -1;if(a.dwHeight>b.dwHeight)return 1;
    if(a.ddpfPixelFormat.dwRGBBitCount<b.ddpfPixelFormat.dwRGBBitCount)return -1;
    if(a.ddpfPixelFormat.dwRGBBitCount>b.ddpfPixelFormat.dwRGBBitCount)return 1;
    return 0;
}
// Original 0x00411730.
HRESULT CALLBACK ModeEnumCallback(DDSURFACEDESC2* mode,void* context){
    auto* driver=static_cast<D3DEnum_DeviceInfo*>(context);
    auto* modes=new DDSURFACEDESC2[driver->dwNumModes+1u];
    memcpy(modes,driver->pddsdModes,driver->dwNumModes*sizeof(DDSURFACEDESC2));
    delete driver->pddsdModes;
    driver->pddsdModes=modes;
    driver->pddsdModes[driver->dwNumModes]=*mode;
    ++driver->dwNumModes;
    return 1;
}
// Original 0x00411800. No capacity check exists for the original array of 20.
HRESULT CALLBACK DeviceEnumCallback(char*,char* name,D3DDEVICEDESC7* description,void* context){
    auto* driver=static_cast<D3DEnum_DeviceInfo*>(context);
    ++g_dwNumDevicesEnumerated;
    auto* device=&g_pDeviceList[g_dwNumDevices];
    *device={};
    device->bHardware=description->dwDevCaps&0x80000u;
    device->ddDeviceDesc=*description;
    device->bDesktopCompatible=driver->bDesktopCompatible;
    device->ddDriverCaps=driver->ddDriverCaps;device->ddHELCaps=driver->ddHELCaps;
    device->guidDevice=description->deviceGUID;device->pDeviceGUID=&device->guidDevice;
    device->pddsdModes=new DDSURFACEDESC2[driver->dwNumModes];
    if(driver->pDriverGUID){
        device->guidDriver=driver->guidDriver;device->pDriverGUID=&device->guidDriver;
        lstrcpynA(device->strDesc,driver->strDesc,39);
    }else{device->pDriverGUID=nullptr;lstrcpynA(device->strDesc,name,39);}
    if(device->pDriverGUID&&!device->bHardware)return 1;
    if(g_fnAppConfirmFn&&FAILED(g_fnAppConfirmFn(&device->ddDriverCaps,&device->ddDeviceDesc)))return 1;
    for(DWORD i=0;i<driver->dwNumModes;++i){
        const auto& mode=driver->pddsdModes[i];
        DWORD bits=mode.ddpfPixelFormat.dwRGBBitCount,mask=device->ddDeviceDesc.dwDeviceRenderBitDepth;
        if((bits==32&&(mask&0x100u))||(bits==24&&(mask&0x200u))||(bits==16&&(mask&0x400u)))
            device->pddsdModes[device->dwNumModes++]=mode;
    }
    if(!device->dwNumModes)return 1;
    for(DWORD i=0;i<device->dwNumModes;++i){
        const auto& mode=device->pddsdModes[i];
        if(mode.dwWidth==640&&mode.dwHeight==480&&mode.ddpfPixelFormat.dwRGBBitCount==16){
            device->ddsdFullscreenMode=mode;device->dwCurrentMode=i;
        }
    }
    device->bWindowed=FALSE;++g_dwNumDevices;
    return 1;
}
// Original 0x00411c60.
BOOL CALLBACK DriverEnumCallback(GUID* guid,char* description,char*,void*,HMONITOR){
    IDirectDraw7* draw;
    if(FAILED(DirectDrawCreateEx(guid,reinterpret_cast<void**>(&draw),recovered_guids::directdraw7,nullptr)))return 1;
    IDirect3D7* d3d;
    if(FAILED(draw->QueryInterface(recovered_guids::direct3d7,reinterpret_cast<void**>(&d3d)))){draw->Release();return 1;}
    D3DEnum_DeviceInfo driver{};lstrcpynA(driver.strDesc,description,39);
    driver.ddDriverCaps.dwSize=380;driver.ddHELCaps.dwSize=380;
    draw->GetCaps(&driver.ddDriverCaps,&driver.ddHELCaps);
    if(guid){driver.guidDriver=*guid;driver.pDriverGUID=&driver.guidDriver;}
    if((driver.ddDriverCaps.dwCaps2&0x80000u)&&!driver.pDriverGUID)driver.bDesktopCompatible=TRUE;
    draw->EnumDisplayModes(0,nullptr,&driver,ModeEnumCallback);
    qsort(driver.pddsdModes,driver.dwNumModes,sizeof(DDSURFACEDESC2),SortModesCallback);
    d3d->EnumDevices(DeviceEnumCallback,&driver);
    if(driver.pddsdModes){delete driver.pddsdModes;driver.pddsdModes=nullptr;}
    d3d->Release();draw->Release();return 1;
}
