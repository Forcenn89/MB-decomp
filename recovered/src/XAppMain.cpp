#include "recovered_services.hpp"
#include "recovered_settings.hpp"
#include "recovered_sprite.hpp"

#include <stdio.h>

// Original XAppMain.obj methods: 0x00425f30-0x00428400.
XFPSDisplay::XFPSDisplay(XApplication* application)
    : app(application), textFPS(new JSprite(application->GetSurfaceList(), 0x00bf, 1)),
      numFPS(new JNumber(application->GetSurfaceList(), 0x00bb, 10)) {
    numFPS->SetDisplayZero(1);
    numFPS->SetNumDigits(3);
}

XFPSDisplay::~XFPSDisplay() = default;

void XFPSDisplay::Render() {
    if (!RegInfo_GetDisplayFPS()) return;

    textFPS->SetPosition(552, 454);
    textFPS->Draw(app->GetBackBuffer());

    const int numberX = 552 + textFPS->GetWidth() + 4;
    numFPS->SetPosition(numberX, 454);
    numFPS->SetNumber(app->GetFPS());
    numFPS->Draw(app->GetBackBuffer());
}

int XHeroStatus::Valid() const {
    return gold >= 0 && gold <= 9999 &&
           life >= 0 && life <= 5 &&
           magicPoint >= 0 && magicPoint <= 10 &&
           magicLevel >= 0 && magicLevel <= 7 &&
           wandType >= 0 && wandType < 6;
}

int XLevelStatus::Valid() const {
    if (currentWorld < 0 || currentWorld >= 4 ||
        currentLevel < 0 || currentLevel >= 10 ||
        maxSelWorld < 0 || maxSelWorld >= 4) return 0;

    for (int world = 0; world < 4; ++world) {
        if (maxSelLevel[world] < 0 || maxSelLevel[world] >= 10) return 0;
        if (bossDefeated[world] < 0 || bossDefeated[world] > 1) return 0;
    }
    return 1;
}

void XLevelStatus::IncreaseLevel() {
    ++currentLevel;
    if (currentLevel >= 10) currentLevel = 0;

    if (currentLevel > maxSelLevel[currentWorld])
        maxSelLevel[currentWorld] = currentLevel;
}

void XLevelStatus::IncreaseWorld() {
    currentLevel = 0;
    bossDefeated[currentWorld] = 1;
    ++currentWorld;
    if (currentWorld >= 4) currentWorld = 0;

    if (bossDefeated[0] == 1 && bossDefeated[1] == 1 &&
        bossDefeated[2] == 1) {
        maxSelWorld = 3;
    } else if (currentWorld == 3) {
        currentWorld = 0;
    }

    if (currentWorld > maxSelWorld) maxSelWorld = currentWorld;
}

int XLevelStatus::IsLastLevel() const { return currentLevel == 9; }
int XLevelStatus::IsLastWorld() const { return currentWorld == 3; }

int XSaveData::Valid() const {
    return month >= 1 && month <= 12 && day >= 1 && day <= 31 &&
           levelStatus.Valid() && heroStatusA.Valid() && heroStatusB.Valid();
}

XApplication::~XApplication() {
    DeleteRegisterInfo();
    _RestoreStickyKeys();
}

void XApplication::DoSaveData() {
    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    saveData.month = static_cast<signed char>(localTime.wMonth);
    saveData.day = static_cast<signed char>(localTime.wDay);

    JWinReg registry;
    JString rootKey("Software\\SaitoGames\\MageBros");
    registry.Create(HKEY_CURRENT_USER, rootKey);

    char valueName[32];
    sprintf(valueName, singlePlayer ? "1P_SLOT%d" : "2P_SLOT%d", saveSlotNo);
    JString saveValueName(valueName);
    registry.SetBinary(saveValueName,
                       reinterpret_cast<const unsigned char*>(&saveData),
                       static_cast<unsigned long>(sizeof(saveData)));
}

void XApplication::PlaySoundA(WORD resId, float soundPosZ, float cameraPosZ) {
    const float pan = (soundPosZ - cameraPosZ) / 240.0f;
    if (pan > -2.0f && pan < 2.0f)
        soundList->PlayStereo(resId, pan, 1.0f, 0);
}

void XApplication::SetSaveData(const XSaveData& source) {
    saveData = source;

    // Recover access in saves made before the fourth-world unlock was fixed.
    XLevelStatus& level = saveData.levelStatus;
    if (level.bossDefeated[0] == 1 && level.bossDefeated[1] == 1 &&
        level.bossDefeated[2] == 1) {
        level.maxSelWorld = 3;
    }
}

XHeroStatus& XApplication::GetHeroStatus(int heroA) {
    return heroA ? saveData.heroStatusA : saveData.heroStatusB;
}

void XApplication::Debug_ShowSphere(const D3DVECTOR&, float) {}

HRESULT XApplication::FinalCleanup() {
    midiList->Stop();

    if (processObj) delete processObj;
    processObj = nullptr;
    if (fpsDisplay) delete fpsDisplay;
    fpsDisplay = nullptr;
    if (statusDisplay) delete statusDisplay;
    statusDisplay = nullptr;
    if (surfaceList) delete surfaceList;
    surfaceList = nullptr;
    if (modelList) delete modelList;
    modelList = nullptr;
    if (soundList) delete soundList;
    soundList = nullptr;
    if (midiList) delete midiList;
    midiList = nullptr;
    if (dinput) delete dinput;
    dinput = nullptr;
    return S_OK;
}

void XApplication::_DisableStickyKeys() {
    prevStikeyKeys.cbSize = sizeof(prevStikeyKeys);
    if (SystemParametersInfoA(0x003a, sizeof(prevStikeyKeys), &prevStikeyKeys, 0) &&
        (prevStikeyKeys.dwFlags & 0x00000002u)) {
        STICKYKEYS disabled = prevStikeyKeys;
        disabled.dwFlags &= ~0x00000005u;
        SystemParametersInfoA(0x003b, sizeof(disabled), &disabled, 0);
    } else {
        prevStikeyKeys.cbSize = 0;
    }

    prevFilterKeys.cbSize = sizeof(prevFilterKeys);
    if (SystemParametersInfoA(0x0032, sizeof(prevFilterKeys), &prevFilterKeys, 0) &&
        (prevFilterKeys.dwFlags & 0x00000002u)) {
        FILTERKEYS disabled = prevFilterKeys;
        disabled.dwFlags &= ~0x00000005u;
        SystemParametersInfoA(0x0033, sizeof(disabled), &disabled, 0);
    } else {
        prevFilterKeys.cbSize = 0;
    }

    prevToggleKeys.cbSize = sizeof(prevToggleKeys);
    if (SystemParametersInfoA(0x0034, sizeof(prevToggleKeys), &prevToggleKeys, 0) &&
        (prevToggleKeys.dwFlags & 0x00000002u)) {
        TOGGLEKEYS disabled = prevToggleKeys;
        disabled.dwFlags &= ~0x00000005u;
        SystemParametersInfoA(0x0035, sizeof(disabled), &disabled, 0);
    } else {
        prevToggleKeys.cbSize = 0;
    }
}

void XApplication::_RestoreStickyKeys() {
    if (prevStikeyKeys.cbSize)
        SystemParametersInfoA(0x003b, sizeof(prevStikeyKeys), &prevStikeyKeys, 0);
    if (prevFilterKeys.cbSize)
        SystemParametersInfoA(0x0033, sizeof(prevFilterKeys), &prevFilterKeys, 0);
    if (prevToggleKeys.cbSize)
        SystemParametersInfoA(0x0035, sizeof(prevToggleKeys), &prevToggleKeys, 0);
}
