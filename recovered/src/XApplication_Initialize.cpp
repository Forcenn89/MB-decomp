#include "recovered_services.hpp"
#include "startup_diagnostics.hpp"
#include "recovered_settings.hpp"
#include "startup_tables.hpp"

// Original 0x004266c0, 560 bytes; base constructor recovered separately.
XApplication::XApplication() {
    singlePlayer=true; saveSlotNo=-1; state=NON; backgroundColor=0;
    dinput=nullptr; midiList=nullptr; soundList=nullptr; surfaceList=nullptr;
    modelList=nullptr; processObj=nullptr; fpsDisplay=nullptr; statusDisplay=nullptr;
    _DisableStickyKeys();
    m_strWinClassName=const_cast<char*>("SAITOGAMES_MAGEBROS_CLASS");
    m_strWindowTitle=const_cast<char*>("Mage Bros.");
    m_bAppUseZBuffer=TRUE; m_fnConfirmDevice=ConfirmDevice; m_bStartFullScreen=TRUE;
    surfaceList=new JSurfaceList(this);
    modelList=new JModelList(this);
    modelList->SetInitRotate(MakeD3DVector(-0x1.921fb6p+0f,0.0f,0.0f));
    modelList->SetInitScale(MakeD3DVector(20.0f, 20.0f, 20.0f));
    saveData.Reset();
}

// Original 0x00426c80, 1683 bytes. Retain all original failure branches:
// SaveRegisterInfo is called even when base Create fails, and a false input
// Create result returns 0, which is S_OK in HRESULT terms in the original.
HRESULT XApplication::Create(HINSTANCE hInst,LPSTR strCmdLine) {
    startup_diagnostics::Mark("app.create.begin");
    LoadRegisterInfo("Software\\SaitoGames\\MageBros");
    startup_diagnostics::Mark("app.settings.loaded");
    HRESULT hr=CD3DApplication::Create(hInst,strCmdLine);
    startup_diagnostics::Mark("app.graphics.create.end");
    SaveRegisterInfo("Software\\SaitoGames\\MageBros");
    if(FAILED(hr)) return hr;
    dinput=new JDInput(m_hWnd);
    if(!dinput->Create()) return S_OK;
    startup_diagnostics::Mark("app.input.ready");
    midiList=new JMidiList(m_hWnd);
    for(const char* file:recovered_startup::midi) midiList->Append(file);
    startup_diagnostics::Mark("app.midi.list.ready");
    soundList=new JSoundList(m_hWnd);
    soundList->Create();
    for(const auto& row:recovered_startup::sounds)
        soundList->CreateSound(static_cast<WORD>(row[0]),row[1]);
    startup_diagnostics::Mark("app.sounds.ready");
    for(const auto& row:recovered_startup::surfaces)
        surfaceList->CreateSurface(static_cast<WORD>(row[0]),static_cast<int>(row[1]));
    for(const auto& row:recovered_startup::models)
        modelList->CreateModel(static_cast<WORD>(row[0]));
    startup_diagnostics::Mark("app.resources.ready");
    fpsDisplay=new XFPSDisplay(this);
    statusDisplay=new XStatusDisplay(this);
    state=RegInfo_GetDisableStartupVideo()?START_TITLE:START_LOGO;
    startup_diagnostics::Mark(state==START_TITLE ? "app.ready.skip_intro" : "app.ready.with_intro");
    return S_OK;
}

// Original 0x00427480, 608 bytes. Results of individual texture calls ignored.
HRESULT XApplication::OneTimeSceneInit() {
    for(const auto& row:recovered_startup::textures)
        D3DTextr_CreateTextureFromResource(static_cast<WORD>(row[0]),row[1],row[2]);
    return S_OK;
}

// Original 0x004276e0, 452 bytes. COM slots and arguments verified with PDB.
HRESULT XApplication::InitDeviceObjects() {
    surfaceList->RestoreAllSurfaces();
    D3DTextr_RestoreAllTextures(m_pd3dDevice);
    m_pd3dDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(27),0);
    m_pd3dDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(26),1);
    m_pd3dDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(137),1);
    m_pd3dDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(7),1);
    D3DMATRIX projection;
    D3DUtil_SetProjectionMatrix(projection,0x1.921fb6p-1f,0.75f,10.0f,1000.0f);
    m_pd3dDevice->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(3),&projection);
    D3DLIGHT7 light;
    D3DUtil_InitLight(light,static_cast<D3DLIGHTTYPE>(3),1.0f,1.0f,-1.0f,-1.0f,0.5f);
    m_pd3dDevice->SetLight(0,&light);
    m_pd3dDevice->LightEnable(0,TRUE);
    m_pd3dDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(139),0xff4c4c4cu);
    return S_OK;
}

// Original 0x004278b0, 32 bytes.
HRESULT XApplication::DeleteDeviceObjects() {
    surfaceList->InvalidateAllSurfaces();
    D3DTextr_InvalidateAllTextures();
    return S_OK;
}
// Original 0x00428180, 27 bytes.
HRESULT XApplication::RestoreSurfaces() {
    surfaceList->RestoreAllSurfaces();
    return S_OK;
}
// Original 0x004281a0, 86 bytes. Checks triangle caps at +0x3c.
HRESULT XApplication::ConfirmDevice(DDCAPS*,D3DDEVICEDESC7* desc) {
    const auto& caps=desc->dpcTriCaps;
    if(!(caps.dwSrcBlendCaps&2u)) return static_cast<HRESULT>(0x80004005u);
    if(!(caps.dwDestBlendCaps&2u)) return static_cast<HRESULT>(0x80004005u);
    if(!(caps.dwTextureCaps&0x80u) && !(caps.dwTextureCaps&4u))
        return static_cast<HRESULT>(0x80004005u);
    return S_OK;
}
