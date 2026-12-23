#include "recovered_application.hpp"
#include "startup_diagnostics.hpp"

#include "recovered_camera.hpp"
#include "recovered_object3d.hpp"
#include "recovered_services.hpp"
#include "recovered_settings.hpp"
#include "recovered_sprite.hpp"

#if defined(MAGEBROS_VULKAN_MENU_ONLY) && (defined(_WIN32) || defined(MAGEBROS_LINUX))
#include "../vulkan/menu/player_character_labels.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {

struct SurfaceSpec {
    WORD resource;
    int colorKey;
};

void CreateSurfaces(XApplication* app, std::initializer_list<SurfaceSpec> specs)
{
    JSurfaceList* surfaces = app->GetSurfaceList();
    for (const SurfaceSpec& spec : specs)
        surfaces->CreateSurface(spec.resource, spec.colorKey);
}

void DestroySurfaces(XApplication* app, std::initializer_list<WORD> resources)
{
    JSurfaceList* surfaces = app->GetSurfaceList();
    for (WORD resource : resources)
        surfaces->DestroySurface(resource);
}

void DrawAt(JSprite* sprite, IDirectDrawSurface7* target, int x, int y)
{
    if (!sprite || !target)
        return;
    sprite->SetPosition(x, y);
    sprite->Draw(target);
}

void DrawCentered(JSprite* sprite, IDirectDrawSurface7* target, int x, int y)
{
    if (!sprite || !target)
        return;
    sprite->SetCenterPos(x, y);
    sprite->Draw(target);
}

void DrawScaledCentered(JSprite* sprite, IDirectDrawSurface7* target,
                        int x, int y, float scale)
{
    if (!sprite || !target)
        return;
    sprite->SetCenterPos(x, y);
    sprite->DrawScale(target, scale);
}

void DrawTitleBackground(XApplication* app, IDirectDrawSurface7* target, DWORD counter)
{
    JSurface* tile = app->GetSurfaceList()->GetByResId(0x1fc);
    if (!target || !tile || !tile->GetDDSurface())
        return;
    const LONG tileWidth = tile->GetWidth();
    const LONG tileHeight = tile->GetHeight();
    if (tileWidth <= 0 || tileHeight <= 0)
        return;

    const LONG width = app->GetScreenWidth();
    const LONG height = app->GetScreenHeight();
    const LONG offset = static_cast<LONG>((counter / 4) % 120);
    for (LONG y = -(offset % tileHeight); y < height; y += tileHeight) {
        for (LONG x = -(offset % tileWidth); x < width; x += tileWidth) {
            RECT dest{std::max<LONG>(0, x), std::max<LONG>(0, y),
                      std::min(width, x + tileWidth), std::min(height, y + tileHeight)};
            RECT source{dest.left - x, dest.top - y, dest.right - x, dest.bottom - y};
            target->Blt(&dest, tile->GetDDSurface(), &source, 0x01000000u, nullptr);
        }
    }
}

void PlayMenuSound(XApplication* app, WORD resource, int looping = 0)
{
    app->GetSoundList()->PlayMono(resource, 1.0f, looping);
}

bool ConfirmPressed(XApplication* app)
{
    JDInput* input = app->GetDInput();
    return CheckButtonPressed(input) != 0;
}

bool CancelPressed(XApplication* app)
{
    auto* input=app->GetDInput();
    return input->GetActionPressed(0,::magebros::vulkan::GameAction::Back) ||
           input->GetActionPressed(1,::magebros::vulkan::GameAction::Back);
}

#ifdef MAGEBROS_VULKAN_MENU_ONLY
constexpr WORD kTitleMenuBitmapBase=0xf000;
constexpr WORD kTitleMenuBitmapCount=23;

MenuBitmap MakeTitleMenuLabelBitmap(const std::wstring& text,
                                    std::size_t yellowFrom=0,bool yellowPrefix=false) {
#if defined(_WIN32) || defined(MAGEBROS_LINUX)
    auto normal=::magebros::vulkan::PlayerCharacterLabel(text,false,yellowFrom,yellowPrefix);
    auto selected=::magebros::vulkan::PlayerCharacterLabel(text,true,yellowFrom,yellowPrefix);
    if(normal.width!=selected.width||normal.height!=selected.height||normal.pixelScale!=selected.pixelScale)
        throw std::runtime_error("Title menu label frames have different sizes.");
    MenuBitmap result{static_cast<int>(normal.width),static_cast<int>(normal.height+selected.height),{},
                      static_cast<int>(normal.pixelScale),false};
    result.pixels.reserve(normal.pixels.size()+selected.pixels.size());
    result.pixels.insert(result.pixels.end(),normal.pixels.begin(),normal.pixels.end());
    result.pixels.insert(result.pixels.end(),selected.pixels.begin(),selected.pixels.end());
    return result;
#else
    (void)text;(void)yellowFrom;(void)yellowPrefix;
    return {240,128,std::vector<std::uint32_t>(240u*128u,0),2,false};
#endif
}

JSprite* MakeTitleMenuLabel(JSurfaceList* surfaces,WORD id,const std::wstring& text,
                            std::size_t yellowFrom=0,bool yellowPrefix=false) {
    surfaces->SetCustomBitmap(id,1,MakeTitleMenuLabelBitmap(text,yellowFrom,yellowPrefix));
    return new JSprite(surfaces,id,2);
}
#endif

void ClampLevelSelection(XLevelStatus& level)
{
    const int maxWorld = std::max(0, std::min(3, static_cast<int>(level.maxSelWorld)));
    int world = std::max(0, std::min(maxWorld, static_cast<int>(level.currentWorld)));
    level.currentWorld = static_cast<signed char>(world);
    const int maxLevel = std::max(0, std::min(127, static_cast<int>(level.maxSelLevel[world])));
    int currentLevel = std::max(0, std::min(maxLevel, static_cast<int>(level.currentLevel)));
    level.currentLevel = static_cast<signed char>(currentLevel);
}

} // namespace

// Original 0x004618a0. The matching PDB supplies the object layout; resource
// IDs, timing thresholds and transitions below follow disassembly/XTitle.asm.
XLogoObject::XLogoObject(XApplication* _app)
#ifdef MAGEBROS_VULKAN_MENU_ONLY
    : XProcessObject(_app), logo(nullptr)
#else
    : XProcessObject(_app), camera(nullptr), logo(nullptr), backWhite(nullptr)
#endif
{
    _app->GetMidiList()->Stop();
    CreateSurfaces(_app, {{0x2d1, 0}});
#ifndef MAGEBROS_VULKAN_MENU_ONLY
    camera = new XCamera(_app);
    camera->ResetForTitle();
#endif
    logo = new JSprite(_app->GetSurfaceList(), 0x2d1, 1);
#ifndef MAGEBROS_VULKAN_MENU_ONLY
    backWhite = new JObject3D_Rect(_app, 40.0f, 40.0f);
    backWhite->UsePerspective(0);
    backWhite->SetTexture(0x13c);
    backWhite->SetAlphaFactor(1.0f);
#endif
    StartProcess(0);
}

XLogoObject::~XLogoObject()
{
#ifndef MAGEBROS_VULKAN_MENU_ONLY
    delete camera;
    camera = nullptr;
#endif
    delete logo;
    logo = nullptr;
#ifndef MAGEBROS_VULKAN_MENU_ONLY
    delete backWhite;
    backWhite = nullptr;
#endif
    DestroySurfaces(app, {0x2d1});
}

void XLogoObject::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    for (DWORD frame = 0; frame < frameCount; ++frame) {
        ++tick;
        if (tick == 50)
            PlayMenuSound(app, 0x2d0);
        if (tick >= 0x3b6) {
            app->SetState(XApplication::START_TITLE);
            state = NON;
            break;
        }
    }
}

void XLogoObject::Render()
{
    if (state == NON)
        return;
#ifdef MAGEBROS_VULKAN_MENU_ONLY
    auto& pixels = app->GetBackBuffer()->bitmap.pixels;
    std::fill(pixels.begin(), pixels.end(), 0xffffffffu);
#else
    camera->DoSetTransform();
    if (backWhite)
        backWhite->Render();
#endif
    const int x = app->GetScreenWidth() / 2;
    const int y = app->GetScreenHeight() / 2;
    DrawScaledCentered(logo, app->GetBackBuffer(), x, y, 1.0f);
}

#ifndef MAGEBROS_VULKAN_MENU_ONLY
// Original 0x00461d50.
XRegisterInfoObject::XRegisterInfoObject(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), titleBack(nullptr),
      cursorLeft(nullptr), cursorRight(nullptr), menuBack(nullptr), regInfo(nullptr),
      screenShot{}, screenPosX{}, localCounter(0)
{
    _app->GetMidiList()->Play(0);
    CreateSurfaces(_app, {{0x1fc, 0}, {0xd0, 1}, {0xd1, 1}, {0xc8, 1},
                          {0x141, 0}, {0x142, 0}, {0x143, 0},
                          {0x2c3, 0}, {0x2c4, 0}, {0x2c5, 0}});

    camera = new XCamera(_app);
    camera->ResetForTitle();
    JSurfaceList* surfaces = _app->GetSurfaceList();
    titleBack = new JSprite(surfaces, 0x1fc, 1);
    cursorLeft = new JSprite(surfaces, 0xd0, 2);
    cursorRight = new JSprite(surfaces, 0xd1, 2);
    menuBack = new JSprite(surfaces, 0xc8, 2);
    regInfo = new JSprite(surfaces, 0x2c3, 1);
    const WORD shots[5] = {0x2c4, 0x2c5, 0x141, 0x142, 0x143};
    for (int i = 0; i < 5; ++i) {
        screenShot[i] = new JSprite(surfaces, shots[i], 1);
        screenPosX[i] = 0x500 + i * 0x180;
    }
    StartFadeIn(0);
}

XRegisterInfoObject::~XRegisterInfoObject()
{
    delete camera;
    camera = nullptr;
    delete titleBack;
    titleBack = nullptr;
    delete cursorLeft;
    cursorLeft = nullptr;
    delete cursorRight;
    cursorRight = nullptr;
    delete menuBack;
    menuBack = nullptr;
    delete regInfo;
    regInfo = nullptr;
    for (JSprite*& sprite : screenShot) {
        delete sprite;
        sprite = nullptr;
    }
    DestroySurfaces(app, {0x1fc, 0xd0, 0xd1, 0xc8, 0x141, 0x142, 0x143,
                          0x2c3, 0x2c4, 0x2c5});
}

void XRegisterInfoObject::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    app->GetDInput()->UpdateInputState();
    tick += frameCount;
    localCounter += frameCount;

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe)
            StartProcess(0);
        return;
    }
    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick >= 0xfe) {
            app->SetState(XApplication::START_SELLEVEL);
            state = NON;
        }
        return;
    }

    const int cursorFrame = ((tick % 50) >= 25) ? 1 : 0;
    if (cursorLeft)
        cursorLeft->SetCurrentFrame(cursorFrame);
    if (cursorRight)
        cursorRight->SetCurrentFrame(cursorFrame);
    if (ConfirmPressed(app) || CancelPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(0);
    }
}

void XRegisterInfoObject::Render()
{
    if (state == NON)
        return;
    camera->DoSetTransform();
    IDirectDrawSurface7* target = app->GetBackBuffer();
    const int width = app->GetScreenWidth();
    const int height = app->GetScreenHeight();
    DrawTitleBackground(app, target, localCounter);

    const int centerX = width / 2;
    const int centerY = height / 2;
    DrawCentered(menuBack, target, centerX, centerY + 92);
    DrawCentered(regInfo, target, centerX, centerY - 38);
    for (int i = 0; i < 5; ++i) {
        if (!screenShot[i])
            continue;
        const int x = centerX + ((screenPosX[i] - static_cast<int>(localCounter / 2)) % 900) - 450;
        DrawCentered(screenShot[i], target, x, centerY + 95);
    }
    DrawCentered(cursorLeft, target, centerX - 175, centerY + 92);
    DrawCentered(cursorRight, target, centerX + 175, centerY + 92);
    RenderFade();
}

#endif // !MAGEBROS_VULKAN_MENU_ONLY

// Original 0x00462b50.
XSelectLevelObject::XSelectLevelObject(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), cursorLeft(nullptr), cursorRight(nullptr),
      cursorUp(nullptr), cursorDown(nullptr), menuItems{}, titleBack(nullptr),
      textUnreg(nullptr), textWorldMap(nullptr), textWorld{}, bmpDot(nullptr),
      bmpDotDash(nullptr), bmpCheck(nullptr), bmpScroll(nullptr), bmpMageIcon(nullptr),
      cursorPos(0), localCounter(0), inSelectLevel(0)
{
    _app->GetMidiList()->Play(0);
    CreateSurfaces(_app, {{0xd0, 1}, {0xd1, 1}, {0x236, 1}, {0x235, 1},
                          {0x1fc, 0}, {0xf7, 1}, {0x222, 1}, {0x226, 1},
                          {0x227, 1}, {0x228, 1}, {0x229, 1}, {0x224, 1},
                          {0x223, 1}, {0x22a, 1}, {0x225, 1}, {0x1fd, 1}, {0xcd, 1},
                          {0xcc, 1}, {0xc8, 1}});
    camera = new XCamera(_app);
    camera->ResetForTitle();

    JSurfaceList* surfaces = _app->GetSurfaceList();
    cursorLeft = new JSprite(surfaces, 0xd0, 2);
    cursorRight = new JSprite(surfaces, 0xd1, 2);
    cursorUp = new JSprite(surfaces, 0x236, 2);
    cursorDown = new JSprite(surfaces, 0x235, 2);
    titleBack = new JSprite(surfaces, 0x1fc, 1);
    textUnreg = new JSprite(surfaces, 0xf7, 1);
    textWorldMap = new JSprite(surfaces, 0x222, 1);
    bmpDot = new JSprite(surfaces, 0x224, 2);
    bmpDotDash = new JSprite(surfaces, 0x223, 1);
    bmpCheck = new JSprite(surfaces, 0x22a, 1);
    bmpScroll = new JSprite(surfaces, 0x225, 1);
    bmpMageIcon = new JSprite(surfaces, 0x1fd, 1);
    for (int i = 0; i < 4; ++i)
        textWorld[i] = new JSprite(surfaces, static_cast<WORD>(0x226 + i), 1);
    menuItems[0] = new JSprite(surfaces, 0xcd, 2);
    menuItems[1] = new JSprite(surfaces, 0xcc, 2);
    menuItems[2] = new JSprite(surfaces, 0xc8, 2);
    _app->GetStatusDisplay()->InitForSelLevel();
    StartFadeIn(0);
}

XSelectLevelObject::~XSelectLevelObject()
{
    delete camera;
    camera = nullptr;
    delete cursorLeft; cursorLeft = nullptr;
    delete cursorRight; cursorRight = nullptr;
    delete cursorUp; cursorUp = nullptr;
    delete cursorDown; cursorDown = nullptr;
    for (JSprite*& sprite : menuItems) { delete sprite; sprite = nullptr; }
    delete titleBack; titleBack = nullptr;
    delete textUnreg; textUnreg = nullptr;
    delete textWorldMap; textWorldMap = nullptr;
    for (JSprite*& sprite : textWorld) { delete sprite; sprite = nullptr; }
    delete bmpDot; bmpDot = nullptr;
    delete bmpDotDash; bmpDotDash = nullptr;
    delete bmpCheck; bmpCheck = nullptr;
    delete bmpScroll; bmpScroll = nullptr;
    delete bmpMageIcon; bmpMageIcon = nullptr;
    DestroySurfaces(app, {0xd0, 0xd1, 0x236, 0x235, 0x1fc, 0xf7, 0x222,
                          0x226, 0x227, 0x228, 0x229, 0x224, 0x223, 0x22a,
                          0x225, 0x1fd, 0xcd, 0xcc, 0xc8});
}

void XSelectLevelObject::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    app->GetDInput()->UpdateInputState();
    tick += frameCount;
    localCounter += frameCount;

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe) {
            inSelectLevel = 0;
            StartProcess(0);
        }
        return;
    }
    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick >= 0xfe) {
            if (processType == 0) {
                XLevelStatus& level = app->GetLevelStatus();
                ClampLevelSelection(level);
                if (!RegInfo_Registered() && level.currentWorld >= 1) {
                    app->SetState(XApplication::START_REGINFO);
                } else {
                    app->DoSaveData();
                    app->SetState(XApplication::START_GAME);
                }
            } else {
                app->DoSaveData();
                app->SetState(XApplication::START_TITLE);
            }
            state = NON;
        }
        return;
    }

    const int cursorFrame = ((tick % 50) >= 25) ? 1 : 0;
    if (cursorLeft) cursorLeft->SetCurrentFrame(cursorFrame);
    if (cursorRight) cursorRight->SetCurrentFrame(cursorFrame);
    if (cursorUp) cursorUp->SetCurrentFrame(cursorFrame);
    if (cursorDown) cursorDown->SetCurrentFrame(cursorFrame);

    XLevelStatus& level = app->GetLevelStatus();
    ClampLevelSelection(level);
    JDInput* input = app->GetDInput();
    const bool up = CheckUpPressed(input) != 0;
    const bool down = CheckDownPressed(input) != 0;
    const bool left = CheckLeftPressed(input) != 0;
    const bool right = CheckRightPressed(input) != 0;
    const bool confirm = ConfirmPressed(app);
    const int maxWorld = std::max(0, std::min(3, static_cast<int>(level.maxSelWorld)));

    if (inSelectLevel) {
        if (left) {
            level.currentLevel = static_cast<signed char>(level.currentLevel - 1);
            const int world = std::max(0, std::min(3, static_cast<int>(level.currentWorld)));
            if (level.currentLevel < 0)
                level.currentLevel = std::max<signed char>(0, level.maxSelLevel[world]);
            PlayMenuSound(app, 0xec);
        } else if (right) {
            const int world = std::max(0, std::min(3, static_cast<int>(level.currentWorld)));
            ++level.currentLevel;
            if (level.currentLevel > level.maxSelLevel[world])
                level.currentLevel = 0;
            PlayMenuSound(app, 0xec);
        } else if (up) {
            --level.currentWorld;
            if (level.currentWorld < 0)
                level.currentWorld = static_cast<signed char>(maxWorld);
            ClampLevelSelection(level);
            PlayMenuSound(app, 0xec);
        } else if (down) {
            ++level.currentWorld;
            if (level.currentWorld > maxWorld)
                level.currentWorld = 0;
            ClampLevelSelection(level);
            PlayMenuSound(app, 0xec);
        }

        if (confirm || CancelPressed(app)) {
            PlayMenuSound(app, 0xed);
            inSelectLevel = 0;
        }
    } else if (CancelPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(1);
    } else if (left || right) {
        const int next = std::clamp(cursorPos + (right ? 1 : -1), 0, 2);
        if (next != cursorPos) PlayMenuSound(app, 0xec);
        cursorPos = next;
    } else if (confirm) {
        PlayMenuSound(app, 0xed);
        if (cursorPos == 1)
            inSelectLevel = 1;
        else
            StartFadeOut(cursorPos == 0 ? 0 : 1);
    }

    for (DWORD i = 0; i < frameCount; ++i)
        app->GetStatusDisplay()->ProcessFrame();
}

void XSelectLevelObject::Render()
{
    if (state == NON)
        return;
    camera->DoSetTransform();
    IDirectDrawSurface7* target = app->GetBackBuffer();
    XLevelStatus& level = app->GetLevelStatus();
    ClampLevelSelection(level);

    DrawTitleBackground(app, target, localCounter);
    DrawCentered(bmpScroll, target, 320, 250);
    DrawCentered(textWorldMap, target, 320, 116);
    int mageX = 0, mageY = -1;
    int worldY = 126 + textWorldMap->GetHeight();
    for (int world = 0; world < 4; ++world) {
        JSprite* label = textWorld[world];
        DrawCentered(label, target, 320, worldY);
        if (level.bossDefeated[world])
            DrawAt(bmpCheck, target, label->GetPosIntX() + label->GetWidth() - 10,
                   label->GetPosIntY() - 4);

        const int dotY = label->GetPosIntY() + label->GetHeight() + 4;
        int dotX = 130;
        for (int levelNo = 0; levelNo < 10; ++levelNo) {
            const bool unlocked = world <= level.maxSelWorld &&
                                  levelNo <= level.maxSelLevel[world];
            bmpDot->SetCurrentFrame(unlocked ? 1 : 0);
            DrawAt(bmpDot, target, dotX, dotY);
            if (levelNo == level.currentLevel && world == level.currentWorld) {
                mageX = dotX - 9;
                mageY = dotY - 12;
            }
            dotX += bmpDot->GetWidth() / 2;
            if (levelNo < 9) {
                DrawAt(bmpDotDash, target, dotX, dotY);
                dotX += bmpDotDash->GetWidth() / 2;
            }
        }
        worldY += label->GetHeight() + 34;
    }
    if (mageY >= 0)
        DrawAt(bmpMageIcon, target, mageX, mageY);

    int menuX = 136;
    for (int i = 0; i < 3; ++i) {
        menuItems[i]->SetCurrentFrame(!inSelectLevel && i == cursorPos ? 0 : 1);
        DrawAt(menuItems[i], target, menuX, 436);
        menuX += menuItems[i]->GetWidth() + 40;
    }
    if (!RegInfo_Registered())
        DrawAt(textUnreg, target, 1, 462);
    if (state == PROCESS && inSelectLevel && mageY >= 0) {
        // Original 0x004647c5: anchor to the mage and compensate for the
        // transparent half of each cursor bitmap. Draw after all map dots.
        const int x = bmpMageIcon->GetCenterIntX();
        const int y = bmpMageIcon->GetCenterIntY() + 2;
        const int horizontalPad = cursorLeft->GetWidth() / 4;
        const int verticalPad = cursorUp->GetWidth() / 4;
        DrawCentered(cursorLeft, target, x + horizontalPad - 20, y);
        DrawCentered(cursorRight, target, x + horizontalPad + 20, y);
        DrawCentered(cursorUp, target, x + verticalPad, y - 20);
        DrawCentered(cursorDown, target, x + verticalPad, y + 20);
    }
    app->GetStatusDisplay()->Render(target);
    RenderFade();
}

// Original 0x00464a30.
XSelectSlot::XSelectSlot(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), cursorLeft(nullptr), cursorRight(nullptr),
      titleBack(nullptr), textUnreg(nullptr), textSelectSlot(nullptr), text1Player(nullptr),
      text2Players(nullptr), textEmpty(nullptr), textDate(nullptr), textLevel(nullptr),
      textDash(nullptr), textMonth(nullptr), textSlotNo(nullptr), bmpSlot{}, menuBack(nullptr),
      numDay(nullptr), numWorld(nullptr), numLevel(nullptr), delTextAskDelete(nullptr),
      delMenuOkay(nullptr), delMenuCancel(nullptr), delBack(nullptr), cursorPos(0),
      delCursorPos(0), localCounter(0), inAskDelete(0), slotEmpty{}, slotData{}
{
    _app->GetMidiList()->Play(0);
    CreateSurfaces(_app, {{0xd0, 1}, {0xd1, 1}, {0x1fc, 0}, {0xf7, 1},
                          {0x23a, 1}, {0x23d, 1}, {0x23c, 1}, {0x238, 1},
                          {0x237, 1}, {0x239, 1}, {0x23e, 1}, {0x23b, 0},
                          {0xc8, 1}, {0x27f, 1}, {0x281, 1}, {0x280, 1}});
    camera = new XCamera(_app);
    camera->ResetForTitle();
    JSurfaceList* surfaces = _app->GetSurfaceList();
    cursorLeft = new JSprite(surfaces, 0xd0, 2);
    cursorRight = new JSprite(surfaces, 0xd1, 2);
    titleBack = new JSprite(surfaces, 0x1fc, 1);
    textUnreg = new JSprite(surfaces, 0xf7, 1);
    textSelectSlot = new JSprite(surfaces, 0x23a, 1);
    text1Player = new JSprite(surfaces, 0x23d, 1);
    text2Players = new JSprite(surfaces, 0x23c, 1);
    textEmpty = new JSprite(surfaces, 0x238, 1);
    textDate = new JSprite(surfaces, 0x237, 1);
    textLevel = new JSprite(surfaces, 0xb9, 1);
    textDash = new JSprite(surfaces, 0x1a3, 1);
    textMonth = new JSprite(surfaces, 0x239, 12);
    textSlotNo = new JSprite(surfaces, 0x23e, 8);
    for (int i = 0; i < 8; ++i) {
        bmpSlot[i] = new JSprite(surfaces, 0x23b, 2);
    }
    menuBack = new JSprite(surfaces, 0xc8, 2);
    numDay = new JNumber(surfaces, 0xba, 10);
    numWorld = new JNumber(surfaces, 0xba, 10);
    numLevel = new JNumber(surfaces, 0xba, 10);
    numDay->SetNumDigits(2);
    numWorld->SetNumDigits(1);
    numLevel->SetNumDigits(2);
    delTextAskDelete = new JSprite(surfaces, 0x27f, 1);
    delMenuOkay = new JSprite(surfaces, 0x281, 2);
    delMenuCancel = new JSprite(surfaces, 0x280, 2);
    // Original 0x00465743: a translucent black band behind the question
    // and the two choices at the bottom of the screen.
    delBack = new JObject3D_Particle(_app, 600.0f, 70.0f);
    delBack->SetTexture(0x218);
    delBack->SetAlphaState(JObject3D::ALPHA_TRANSPARENT);
    delBack->SetAlphaFactor(0.9f);
    D3DVECTOR deletePanelPos{};
    deletePanelPos.y = -177.0f;
    delBack->SetWorldPos(deletePanelPos);
    delTextAskDelete->SetCenterPos(320, 427);
    delMenuOkay->SetCenterPos(264, 457);
    delMenuCancel->SetCenterPos(376, 457);
    for (XSaveData& data : slotData)
        data.Reset();
    _LoadSlots();
    StartFadeIn(0);
}

XSelectSlot::~XSelectSlot()
{
    delete camera; camera = nullptr;
    delete cursorLeft; cursorLeft = nullptr;
    delete cursorRight; cursorRight = nullptr;
    delete titleBack; titleBack = nullptr;
    delete textUnreg; textUnreg = nullptr;
    delete textSelectSlot; textSelectSlot = nullptr;
    delete text1Player; text1Player = nullptr;
    delete text2Players; text2Players = nullptr;
    delete textEmpty; textEmpty = nullptr;
    delete textDate; textDate = nullptr;
    delete textLevel; textLevel = nullptr;
    delete textDash; textDash = nullptr;
    delete textMonth; textMonth = nullptr;
    delete textSlotNo; textSlotNo = nullptr;
    for (JSprite*& sprite : bmpSlot) { delete sprite; sprite = nullptr; }
    delete menuBack; menuBack = nullptr;
    delete numDay; numDay = nullptr;
    delete numWorld; numWorld = nullptr;
    delete numLevel; numLevel = nullptr;
    delete delTextAskDelete; delTextAskDelete = nullptr;
    delete delMenuOkay; delMenuOkay = nullptr;
    delete delMenuCancel; delMenuCancel = nullptr;
    delete delBack; delBack = nullptr;
    DestroySurfaces(app, {0xd0, 0xd1, 0x1fc, 0xf7, 0x23a, 0x23d, 0x23c,
                          0x238, 0x237, 0x239, 0x23e, 0x23b, 0xc8,
                          0x27f, 0x281, 0x280});
}

void XSelectSlot::_LoadSlots()
{
    for (int i = 0; i < 8; ++i) {
        slotEmpty[i] = 1;
        slotData[i].Reset();
    }

    JWinReg registry;
    registry.Create(HKEY_CURRENT_USER, JString("Software\\SaitoGames\\MageBros"));
    for (int i = 0; i < 8; ++i) {
        char valueName[32] = {};
        wsprintfA(valueName, app->singlePlayer ? "1P_SLOT%d" : "2P_SLOT%d", i);
        const int read = registry.GetBinary(JString(valueName),
                                            reinterpret_cast<unsigned char*>(&slotData[i]),
                                            sizeof(XSaveData));
        if (read && slotData[i].Valid())
            slotEmpty[i] = 0;
        else
            slotData[i].Reset();
    }
}

bool XSelectSlot::_DeleteSlot()
{
    if (cursorPos < 0 || cursorPos >= 8)
        return false;
    char valueName[32] = {};
    wsprintfA(valueName, app->singlePlayer ? "1P_SLOT%d" : "2P_SLOT%d", cursorPos);
    JWinReg registry;
    registry.Create(HKEY_CURRENT_USER, JString("Software\\SaitoGames\\MageBros"));
    if (!registry.DeleteValue(JString(valueName)))
        return false;

    slotData[cursorPos].Reset();
    slotEmpty[cursorPos] = 1;
    return true;
}

void XSelectSlot::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    app->GetDInput()->UpdateInputState();
    tick += frameCount;
    localCounter += frameCount;

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe) {
            cursorPos = 0;
            StartProcess(0);
        }
        return;
    }
    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick >= 0xfe) {
            if (processType == 0) {
                app->saveSlotNo = cursorPos;
                app->SetSaveData(slotData[cursorPos]);
                app->SetState(XApplication::START_SELLEVEL);
            } else {
                app->SetState(XApplication::START_TITLE);
            }
            state = NON;
        }
        return;
    }

    const int cursorFrame = ((tick % 50) >= 25) ? 1 : 0;
    cursorLeft->SetCurrentFrame(cursorFrame);
    cursorRight->SetCurrentFrame(cursorFrame);
    JDInput* input = app->GetDInput();

    if (inAskDelete) {
        if (CheckLeftPressed(input) && delCursorPos == 1) {
            delCursorPos = 0;
            PlayMenuSound(app, 0xec);
        } else if (CheckRightPressed(input) && delCursorPos == 0) {
            delCursorPos = 1;
            PlayMenuSound(app, 0xec);
        }
        if (CancelPressed(app)) {
            inAskDelete = 0;
            PlayMenuSound(app, 0xed);
        } else if (ConfirmPressed(app)) {
            if (delCursorPos == 0) {
                PlayMenuSound(app, _DeleteSlot() ? 0x284 : 0x282);
            } else {
                PlayMenuSound(app, 0xed);
            }
            inAskDelete = 0;
        }
        return;
    }

    bool moved = false;
    if (CheckUpPressed(input)) {
        cursorPos = (cursorPos + 8) % 9;
        moved = true;
    } else if (CheckDownPressed(input)) {
        cursorPos = (cursorPos + 1) % 9;
        moved = true;
    }
    if (moved)
        PlayMenuSound(app, 0xec);

    if (input->GetKeyboardPressed(0xd3)) {
        if (cursorPos < 8 && !slotEmpty[cursorPos]) {
            inAskDelete = 1;
            delCursorPos = 1;
            PlayMenuSound(app, 0x282);
        } else {
            PlayMenuSound(app, 0x283);
        }
        return;
    }
    if (CancelPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(1);
    } else if (ConfirmPressed(app)) {
        if (cursorPos == 8) {
            PlayMenuSound(app, 0xed);
            StartFadeOut(1);
            return;
        }
        PlayMenuSound(app, 0xed);
        if (slotEmpty[cursorPos])
            slotData[cursorPos].Reset();
        StartFadeOut(0);
    }
}

void XSelectSlot::Render()
{
    if (state == NON)
        return;
    camera->DoSetTransform();
    IDirectDrawSurface7* target = app->GetBackBuffer();
    constexpr int centerX = 320;
    constexpr int headerY = 36;
    DrawTitleBackground(app, target, localCounter);
    DrawCentered(app->singlePlayer ? text1Player : text2Players, target, centerX, headerY);

    int slotY = headerY + text1Player->GetHeight() + 24;
    for (int i = 0; i < 8; ++i) {
        JSprite* panel = bmpSlot[i];
        panel->SetCurrentFrame(i == cursorPos ? 0 : 1);
        DrawCentered(panel, target, centerX, slotY);
        int x = panel->GetPosIntX() + 8;
        const int y = panel->GetPosIntY();

        textSlotNo->SetCurrentFrame(i);
        DrawAt(textSlotNo, target, x, y - 5);
        x += textSlotNo->GetWidth() + 8;
        if (slotEmpty[i]) {
            DrawAt(textEmpty, target, x, y + 8);
        } else {
            DrawAt(textDate, target, x, y + 8);
            x += textDate->GetWidth() + 4;
            textMonth->SetCurrentFrame(std::clamp(static_cast<int>(slotData[i].month) - 1, 0, 11));
            DrawAt(textMonth, target, x, y + 8);
            x += textMonth->GetWidth() + 4;
            numDay->SetNumber(slotData[i].day);
            numDay->SetPosition(x, y + 8);
            numDay->Draw(target);
            x += numDay->GetWidth() + 10;
            DrawAt(textLevel, target, x, y + 8);
            x += textLevel->GetWidth() + 4;
            numWorld->SetNumber(slotData[i].levelStatus.currentWorld + 1);
            numWorld->SetPosition(x, y + 8);
            numWorld->Draw(target);
            x += numWorld->GetWidth();
            DrawAt(textDash, target, x, y + 8);
            x += textDash->GetWidth() / 3;
            numLevel->SetNumber(slotData[i].levelStatus.currentLevel + 1);
            numLevel->SetPosition(x, y + 8);
            numLevel->Draw(target);
        }
        slotY += panel->GetHeight() + 2;
    }

    menuBack->SetCurrentFrame(cursorPos == 8 ? 0 : 1);
    DrawCentered(menuBack, target, centerX, slotY + 2);
    DrawCentered(textSelectSlot, target, centerX, 464);
    if (!RegInfo_Registered())
        DrawAt(textUnreg, target, 1, 462);

    if (state == PROCESS && inAskDelete) {
        delBack->Render2(camera->GetViewMatrix());
        delTextAskDelete->Draw(target);
        delMenuOkay->SetCurrentFrame(delCursorPos == 0 ? 0 : 1);
        delMenuCancel->SetCurrentFrame(delCursorPos == 1 ? 0 : 1);
        delMenuOkay->Draw(target);
        delMenuCancel->Draw(target);
        JSprite* selected = delCursorPos == 0 ? delMenuOkay : delMenuCancel;
        DrawAt(cursorLeft, target, selected->GetPosIntX() - cursorLeft->GetWidth() / 2 - 2,
               selected->GetPosIntY());
        DrawAt(cursorRight, target, selected->GetPosIntX() + selected->GetWidth() + 2,
               selected->GetPosIntY());
    }
    RenderFade();
}

#ifndef MAGEBROS_VULKAN_MENU_ONLY
// Original 0x00467350.
XTitleObject::XTitleObject(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), cursorLeft(nullptr), cursorRight(nullptr),
      menuItems{}, titleLogo(nullptr), titleBack(nullptr), textCopyright(nullptr),
      textUnreg(nullptr), titleLogoLight(nullptr), mageA(nullptr), mageB(nullptr),
      cursorPos(-1), localCounter(0)
{
    startup_diagnostics::Mark("title.midi.begin");
    _app->GetMidiList()->Play(0);
    startup_diagnostics::Mark("title.midi.end");
    CreateSurfaces(_app, {{0xd0, 1}, {0xd1, 1}, {0x1fa, 1}, {0x1fc, 0},
                          {0xf8, 1}, {0xf7, 1}, {0x233, 1}, {0x232, 1}, {0xc9, 1}});
    startup_diagnostics::Mark("title.surfaces.ready");
    camera = new XCamera(_app);
    camera->ResetForTitle();
    JSurfaceList* surfaces = _app->GetSurfaceList();
    cursorLeft = new JSprite(surfaces, 0xd0, 2);
    cursorRight = new JSprite(surfaces, 0xd1, 2);
    titleLogo = new JSprite(surfaces, 0x1fa, 1);
    titleBack = new JSprite(surfaces, 0x1fc, 1);
    textCopyright = new JSprite(surfaces, 0xf8, 1);
    textUnreg = new JSprite(surfaces, 0xf7, 1);
    menuItems[0] = new JSprite(surfaces, 0x233, 2);
    menuItems[1] = new JSprite(surfaces, 0x232, 2);
    menuItems[2] = new JSprite(surfaces, 0xc9, 2);

    titleLogoLight = new JObject3D_Particle(_app, 555.0f, 208.125f);
    titleLogoLight->SetWorldPos(MakeD3DVector(0.0f, 120.0f, 0.0f));
    titleLogoLight->SetTexture(0x1fb);
    titleLogoLight->UsePerspective(1);
    titleLogoLight->SetFilterState(JObject3D::FILTER_LINEAR);
    titleLogoLight->SetAlphaState(JObject3D::ALPHA_PARTICLE);
    mageA = new JObject3D_Particle(_app, 180.0f, 180.0f);
    mageA->SetWorldPos(MakeD3DVector(-140.0f, -50.0f, 0.0f));
    mageA->SetTexture(0x208);
    mageA->UsePerspective(1);
    mageA->SetFilterState(JObject3D::FILTER_LINEAR);
    mageA->SetAlphaFactor(0.8f);
    mageB = new JObject3D_Particle(_app, 180.0f, 180.0f);
    mageB->SetWorldPos(MakeD3DVector(140.0f, -50.0f, 0.0f));
    mageB->SetTexture(0x207);
    mageB->UsePerspective(1);
    mageB->SetFilterState(JObject3D::FILTER_LINEAR);
    mageB->SetAlphaFactor(0.8f);
    StartFadeIn(0);
}

XTitleObject::~XTitleObject()
{
    delete camera; camera = nullptr;
    delete cursorLeft; cursorLeft = nullptr;
    delete cursorRight; cursorRight = nullptr;
    for (JSprite*& sprite : menuItems) { delete sprite; sprite = nullptr; }
    delete titleLogo; titleLogo = nullptr;
    delete titleBack; titleBack = nullptr;
    delete textCopyright; textCopyright = nullptr;
    delete textUnreg; textUnreg = nullptr;
    delete titleLogoLight; titleLogoLight = nullptr;
    delete mageA; mageA = nullptr;
    delete mageB; mageB = nullptr;
    DestroySurfaces(app, {0xd0, 0xd1, 0x1fa, 0x1fc, 0xf8, 0xf7,
                          0x233, 0x232, 0xc9});
}

void XTitleObject::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    tick += frameCount;
    localCounter += frameCount;
    app->GetDInput()->UpdateInputState();

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe) {
            cursorPos = 0;
            StartProcess(0);
        }
        return;
    }
    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick >= 0xfe) {
            if (processType == 0 || processType == 1) {
                app->singlePlayer = processType == 0;
                app->SetState(XApplication::START_SELSLOT);
            } else {
                app->SetState(XApplication::EXIT);
            }
            state = NON;
        }
        return;
    }

    const int cursorFrame = ((tick % 50) >= 25) ? 1 : 0;
    cursorLeft->SetCurrentFrame(cursorFrame);
    cursorRight->SetCurrentFrame(cursorFrame);

    if (CheckUpPressed(app->GetDInput())) {
        cursorPos = (cursorPos + 2) % 3;
        PlayMenuSound(app, 0xec);
    } else if (CheckDownPressed(app->GetDInput())) {
        cursorPos = (cursorPos + 1) % 3;
        PlayMenuSound(app, 0xec);
    }

    if (CancelPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(2);
    } else if (ConfirmPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(cursorPos);
    }
}

void XTitleObject::Render()
{
    if (state == NON)
        return;
    camera->DoSetTransform();
    IDirectDrawSurface7* target = app->GetBackBuffer();
    DrawTitleBackground(app, target, localCounter);

    const float phase = static_cast<float>(localCounter % 628) / 100.0f;
    if (titleLogoLight) {
        titleLogoLight->SetAlphaFactor(0.6f + 0.3f * static_cast<float>(std::sin(phase)));
        titleLogoLight->Render2(camera->GetViewMatrix());
    }
    if (mageA) {
        mageA->SetAlphaFactor(0.55f + 0.25f * static_cast<float>(std::sin(phase * 1.4f)));
        mageA->Render2(camera->GetViewMatrix());
    }
    if (mageB) {
        mageB->SetAlphaFactor(0.55f + 0.25f * static_cast<float>(std::sin(phase * 1.2f + 2.0f)));
        mageB->Render2(camera->GetViewMatrix());
    }
    DrawCentered(titleLogo, target, 320, 100);
    DrawCentered(textCopyright, target, 320, 180);
    int menuY = 386;
    for (int i = 0; i < 3; ++i) {
        JSprite* item = menuItems[i];
        item->SetCurrentFrame(i == cursorPos ? 0 : 1);
        DrawCentered(item, target, 320, menuY);
        if (state == PROCESS && i == cursorPos) {
            const int x = item->GetPosIntX();
            const int y = item->GetPosIntY();
            DrawAt(cursorLeft, target, x - cursorLeft->GetWidth() / 2 - 2, y);
            DrawAt(cursorRight, target, x + item->GetWidth() + 2, y);
        }
        menuY += item->GetHeight() + 4;
    }
    if (!RegInfo_Registered())
        DrawAt(textUnreg, target, 1, 462);
    RenderFade();
}
#else
XTitleObject::XTitleObject(XApplication* _app)
    : XProcessObject(_app),camera(nullptr),cursorLeft(nullptr),cursorRight(nullptr),
      mainItems{},standardItems{},optionsHeading(nullptr),optionsBack(nullptr),optionsMusic(nullptr),
      optionsAa{},optionsToggles{},optionsVolume(nullptr),titleLogo(nullptr),titleBack(nullptr),
      textCopyright(nullptr),textUnreg(nullptr),titleLogoLight(nullptr),mageA(nullptr),mageB(nullptr),
      page(Page::Main),mainCursorPos(0),standardCursorPos(0),optionsCursorPos(0),
      volumeBitmapId(0),localCounter(0)
{
    startup_diagnostics::Mark("title.midi.begin");
    _app->GetMidiList()->Play(0);
    startup_diagnostics::Mark("title.midi.end");
    CreateSurfaces(_app,{{0xd0,1},{0xd1,1},{0x1fa,1},{0x1fc,0},{0xf8,1},{0xf7,1}});
    startup_diagnostics::Mark("title.surfaces.ready");
    camera=new XCamera(_app);camera->ResetForTitle();
    auto* surfaces=_app->GetSurfaceList();
    cursorLeft=new JSprite(surfaces,0xd0,2);cursorRight=new JSprite(surfaces,0xd1,2);
    titleLogo=new JSprite(surfaces,0x1fa,1);titleBack=new JSprite(surfaces,0x1fc,1);
    textCopyright=new JSprite(surfaces,0xf8,1);textUnreg=new JSprite(surfaces,0xf7,1);
    WORD labelId=kTitleMenuBitmapBase;
    const auto label=[&](const wchar_t* text){return MakeTitleMenuLabel(surfaces,labelId++,text);};
    const auto splitLabel=[&](const wchar_t* prefix,const wchar_t* value){
        std::wstring text(prefix);const auto split=text.size();text+=value;
        return MakeTitleMenuLabel(surfaces,labelId++,text,split,true);
    };
    mainItems[0]=label(L"STANDARD GAME");
    mainItems[1]=label(L"CUSTOM MAPS");
    mainItems[2]=label(L"MAP EDITOR");
    mainItems[3]=label(L"OPTIONS");
    mainItems[4]=label(L"EXIT");
    standardItems[0]=label(L"1 PLAYER");
    standardItems[1]=label(L"2 PLAYERS");
    standardItems[2]=label(L"BACK");
    optionsHeading=label(L"OPTIONS");
    optionsBack=label(L"BACK");
    optionsMusic=label(L"MUSIC VOLUME");
    optionsAa[0]=splitLabel(L"AA ",L"FXAA");
    optionsAa[1]=splitLabel(L"AA ",L"SMAA");
    optionsAa[2]=splitLabel(L"AA ",L"OFF");
    optionsToggles[0][0]=splitLabel(L"AMBIENT OCCLUSION ",L"OFF");
    optionsToggles[0][1]=splitLabel(L"AMBIENT OCCLUSION ",L"ON");
    optionsToggles[1][0]=splitLabel(L"DYNAMIC LIGHTS ",L"OFF");
    optionsToggles[1][1]=splitLabel(L"DYNAMIC LIGHTS ",L"ON");
    optionsToggles[2][0]=splitLabel(L"DYNAMIC SHADOWS ",L"OFF");
    optionsToggles[2][1]=splitLabel(L"DYNAMIC SHADOWS ",L"ON");
    optionsToggles[3][0]=splitLabel(L"HD TEXTURES ",L"OFF");
    optionsToggles[3][1]=splitLabel(L"HD TEXTURES ",L"ON");
    volumeBitmapId=labelId++;
    optionsVolume=MakeTitleMenuLabel(surfaces,volumeBitmapId,L"100%",std::wstring::npos);
    if(labelId!=kTitleMenuBitmapBase+kTitleMenuBitmapCount)
        throw std::runtime_error("Unexpected number of title menu labels.");

    titleLogoLight=new JObject3D_Particle(_app,555.0f,208.125f);
    titleLogoLight->SetWorldPos(MakeD3DVector(0.0f,120.0f,0.0f));
    titleLogoLight->SetTexture(0x1fb);titleLogoLight->UsePerspective(1);
    titleLogoLight->SetFilterState(JObject3D::FILTER_LINEAR);
    titleLogoLight->SetAlphaState(JObject3D::ALPHA_PARTICLE);
    mageA=new JObject3D_Particle(_app,180.0f,180.0f);
    mageA->SetWorldPos(MakeD3DVector(-140.0f,-50.0f,0.0f));mageA->SetTexture(0x208);
    mageA->UsePerspective(1);mageA->SetFilterState(JObject3D::FILTER_LINEAR);mageA->SetAlphaFactor(0.8f);
    mageB=new JObject3D_Particle(_app,180.0f,180.0f);
    mageB->SetWorldPos(MakeD3DVector(140.0f,-50.0f,0.0f));mageB->SetTexture(0x207);
    mageB->UsePerspective(1);mageB->SetFilterState(JObject3D::FILTER_LINEAR);mageB->SetAlphaFactor(0.8f);
    StartFadeIn(0);
}

XTitleObject::~XTitleObject()
{
    delete camera;delete cursorLeft;delete cursorRight;
    for(auto*& item:mainItems){delete item;item=nullptr;}
    for(auto*& item:standardItems){delete item;item=nullptr;}
    delete optionsHeading;delete optionsBack;delete optionsMusic;
    for(auto*& item:optionsAa){delete item;item=nullptr;}
    for(auto& group:optionsToggles)for(auto*& item:group){delete item;item=nullptr;}
    delete optionsVolume;delete titleLogo;delete titleBack;delete textCopyright;delete textUnreg;
    delete titleLogoLight;delete mageA;delete mageB;
    for(WORD i=0;i<kTitleMenuBitmapCount;++i)
        app->GetSurfaceList()->DestroySurface(static_cast<WORD>(kTitleMenuBitmapBase+i));
    DestroySurfaces(app,{0xd0,0xd1,0x1fa,0x1fc,0xf8,0xf7});
}

void XTitleObject::ProcessFrame(DWORD frameCount)
{
    if(state==NON)return;
    tick+=frameCount;localCounter+=frameCount;app->GetDInput()->UpdateInputState();
    if(state==FADEIN){ProcessFadeIn();if(tick>=0xfe){mainCursorPos=0;page=Page::Main;StartProcess(0);}return;}
    if(state==FADEOUT){
        ProcessFadeOut();
        if(tick>=0xfe){
            if(processType==0||processType==1){app->singlePlayer=processType==0;app->SetState(XApplication::START_SELSLOT);}
            else app->SetState(XApplication::EXIT);
            state=NON;
        }
        return;
    }
    const int cursorFrame=(tick%50)>=25?1:0;
    cursorLeft->SetCurrentFrame(cursorFrame);cursorRight->SetCurrentFrame(cursorFrame);
    auto options=app->GetMenuOptions();
    const auto updateOptions=[&](){
        app->UpdateMenuOptions(options);
        app->GetSurfaceList()->SetCustomBitmap(volumeBitmapId,1,
            MakeTitleMenuLabelBitmap(std::to_wstring(options.musicVolume)+L"%",std::wstring::npos));
    };
    if(page==Page::Main){
        if(CheckUpPressed(app->GetDInput())){mainCursorPos=(mainCursorPos+4)%5;PlayMenuSound(app,0xec);}
        else if(CheckDownPressed(app->GetDInput())){mainCursorPos=(mainCursorPos+1)%5;PlayMenuSound(app,0xec);}
        if(CancelPressed(app)){PlayMenuSound(app,0xed);StartFadeOut(2);}
        else if(ConfirmPressed(app)){
            if(mainCursorPos==0){page=Page::StandardGame;standardCursorPos=0;PlayMenuSound(app,0xed);}
            else if(mainCursorPos==1){app->RequestCustomMaps();PlayMenuSound(app,0xed);}
            else if(mainCursorPos==2){app->RequestMapEditor();PlayMenuSound(app,0xed);}
            else if(mainCursorPos==3){
                page=Page::Options;optionsCursorPos=0;
                app->GetSurfaceList()->SetCustomBitmap(volumeBitmapId,1,
                    MakeTitleMenuLabelBitmap(std::to_wstring(options.musicVolume)+L"%",std::wstring::npos));
                PlayMenuSound(app,0xed);
            }else if(mainCursorPos==4){PlayMenuSound(app,0xed);StartFadeOut(2);}
        }
        return;
    }
    if(page==Page::StandardGame){
        if(CheckUpPressed(app->GetDInput())){standardCursorPos=(standardCursorPos+2)%3;PlayMenuSound(app,0xec);}
        else if(CheckDownPressed(app->GetDInput())){standardCursorPos=(standardCursorPos+1)%3;PlayMenuSound(app,0xec);}
        if(CancelPressed(app)){page=Page::Main;PlayMenuSound(app,0xec);}
        else if(ConfirmPressed(app)){
            if(standardCursorPos==2){page=Page::Main;PlayMenuSound(app,0xec);}
            else{PlayMenuSound(app,0xed);StartFadeOut(standardCursorPos);}
        }
        return;
    }

    if(CheckUpPressed(app->GetDInput())){optionsCursorPos=(optionsCursorPos+6)%7;PlayMenuSound(app,0xec);}
    else if(CheckDownPressed(app->GetDInput())){optionsCursorPos=(optionsCursorPos+1)%7;PlayMenuSound(app,0xec);}
    const bool left=CheckLeftPressed(app->GetDInput())!=0;
    const bool right=CheckRightPressed(app->GetDInput())!=0;
    const bool confirm=ConfirmPressed(app);
    if(CancelPressed(app)||(optionsCursorPos==0&&(confirm||right))){
        page=Page::Main;mainCursorPos=3;PlayMenuSound(app,0xec);return;
    }
    if(optionsCursorPos==1&&left!=right){
        const int next=std::clamp(options.musicVolume+(right?10:-10),0,100);
        if(next!=options.musicVolume){options.musicVolume=next;updateOptions();PlayMenuSound(app,0xec);}
        return;
    }
    if(optionsCursorPos==2&&(confirm||left!=right)){
        const int current=options.fxaa?0:options.smaa?1:2;
        const int next=(current+(left&&!right?2:1))%3;
        options.fxaa=next==0;options.smaa=next==1;
        updateOptions();PlayMenuSound(app,0xec);return;
    }
    if(optionsCursorPos>=3&&(confirm||left!=right)){
        switch(optionsCursorPos){
        case 3:options.ambientOcclusion=!options.ambientOcclusion;break;
        case 4:options.dynamicLights=!options.dynamicLights;break;
        case 5:options.dynamicShadows=!options.dynamicShadows;break;
        case 6:options.hdTextures=!options.hdTextures;break;
        default:break;
        }
        updateOptions();PlayMenuSound(app,0xec);
    }
}

void XTitleObject::Render()
{
    if(state==NON)return;
    camera->DoSetTransform();
    auto* target=app->GetBackBuffer();
    DrawTitleBackground(app,target,localCounter);
    if(page!=Page::Options){
        const float phase=static_cast<float>(localCounter%628)/100.0f;
        if(titleLogoLight){titleLogoLight->SetAlphaFactor(0.6f+0.3f*static_cast<float>(std::sin(phase)));titleLogoLight->Render2(camera->GetViewMatrix());}
        if(mageA){mageA->SetAlphaFactor(0.55f+0.25f*static_cast<float>(std::sin(phase*1.4f)));mageA->Render2(camera->GetViewMatrix());}
        if(mageB){mageB->SetAlphaFactor(0.55f+0.25f*static_cast<float>(std::sin(phase*1.2f+2.0f)));mageB->Render2(camera->GetViewMatrix());}
        DrawCentered(titleLogo,target,320,100);DrawCentered(textCopyright,target,320,180);
        if(page==Page::Main){
            for(int i=0;i<5;++i){
                auto* item=mainItems[i];item->SetCurrentFrame(i==mainCursorPos?1:0);
                const int top=276+i*36;DrawCentered(item,target,320,top+item->GetHeight()/2);
                if(state==PROCESS&&i==mainCursorPos){
                    DrawAt(cursorLeft,target,item->GetPosIntX()-cursorLeft->GetWidth()/2-2,top+6);
                    DrawAt(cursorRight,target,item->GetPosIntX()+item->GetWidth()+2,top+6);
                }
            }
        }else{
            auto* heading=mainItems[0];heading->SetCurrentFrame(0);DrawCentered(heading,target,320,260);
            for(int i=0;i<3;++i){
                auto* item=standardItems[i];item->SetCurrentFrame(i==standardCursorPos?1:0);
                const int top=306+i*40;DrawCentered(item,target,320,top+item->GetHeight()/2);
                if(state==PROCESS&&i==standardCursorPos){
                    DrawAt(cursorLeft,target,item->GetPosIntX()-cursorLeft->GetWidth()/2-2,top+6);
                    DrawAt(cursorRight,target,item->GetPosIntX()+item->GetWidth()+2,top+6);
                }
            }
        }
    }else{
        optionsHeading->SetCurrentFrame(0);DrawCentered(optionsHeading,target,320,34);
        const auto options=app->GetMenuOptions();
        const int aa=options.fxaa?0:options.smaa?1:2;
        JSprite* rows[]={optionsBack,optionsMusic,optionsAa[aa],
            optionsToggles[0][options.ambientOcclusion?1:0],optionsToggles[1][options.dynamicLights?1:0],
            optionsToggles[2][options.dynamicShadows?1:0],optionsToggles[3][options.hdTextures?1:0]};
        for(int row=0;row<7;++row){
            auto* item=rows[row];const int top=110+46*row;
            item->SetCurrentFrame(row==optionsCursorPos?1:0);
            int selectionLeft=item->GetPosIntX();
            int selectionRight=selectionLeft+item->GetWidth();
            if(row==1){
                optionsVolume->SetCurrentFrame(row==optionsCursorPos?1:0);
                constexpr int valueGap=8;
                const int totalWidth=item->GetWidth()+valueGap+optionsVolume->GetWidth();
                selectionLeft=320-totalWidth/2;
                selectionRight=selectionLeft+totalWidth;
                DrawAt(item,target,selectionLeft,top);
                DrawAt(optionsVolume,target,selectionLeft+item->GetWidth()+valueGap,top);
            }else{
                DrawCentered(item,target,320,top+item->GetHeight()/2);
                selectionLeft=item->GetPosIntX();
                selectionRight=selectionLeft+item->GetWidth();
            }
            if(state==PROCESS&&row==optionsCursorPos){
                DrawAt(cursorLeft,target,selectionLeft-cursorLeft->GetWidth()/2-2,top+6);
                DrawAt(cursorRight,target,selectionRight+2,top+6);
            }
        }
    }
    if(!RegInfo_Registered())DrawAt(textUnreg,target,1,462);
    RenderFade();
}
#endif

#ifndef MAGEBROS_VULKAN_MENU_ONLY
// Original 0x004688a0.
XEndingObject::XEndingObject(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), filmUpper(nullptr), filmLower(nullptr),
      credit{}, wallLeft(nullptr), wallRight(nullptr), floor(nullptr), mageBodyA(nullptr),
      mageBodyB(nullptr), mageWandA(nullptr), mageWandB(nullptr), shadowA(nullptr),
      shadowB(nullptr), textureOffset(0.0f), localCounter(0), creditIndex(-1),
      creditPosX(-180), creditState(NONE)
{
    _app->GetMidiList()->Play(0);
    CreateSurfaces(_app, {{0x2cb, 0}, {0x2ca, 0}, {0x2cc, 1}, {0x2cd, 1},
                          {0x2ce, 1}, {0x2cf, 0}});
    camera = new XCamera(_app);
    camera->ResetForEnding();
    JSurfaceList* surfaces = _app->GetSurfaceList();
    filmUpper = new JSprite(surfaces, 0x2cb, 1);
    filmLower = new JSprite(surfaces, 0x2ca, 1);
    for (int i = 0; i < 4; ++i)
        credit[i] = new JSprite(surfaces, static_cast<WORD>(0x2cc + i), 1);

    wallLeft = new JObject3D_Rect(_app, 260.0f, 520.0f);
    wallLeft->SetTexture(0x2c8);
    wallLeft->UsePerspective(0);
    wallLeft->SetFilterState(JObject3D::FILTER_LINEAR);
    wallRight = new JObject3D_Rect(_app, 260.0f, 520.0f);
    wallRight->SetTexture(0x2c7);
    wallRight->UsePerspective(0);
    wallRight->SetFilterState(JObject3D::FILTER_LINEAR);
    floor = new JObject3D_Rect(_app, 520.0f, 520.0f);
    floor->SetTexture(0x2c7);
    floor->UsePerspective(0);
    floor->SetFilterState(JObject3D::FILTER_LINEAR);

    JModelList* models = _app->GetModelList();
    const D3DVECTOR posA = MakeD3DVector(-40.0f, -50.0f, -280.0f);
    const D3DVECTOR posB = MakeD3DVector(40.0f, -50.0f, -280.0f);
    const float yaw = 3.1415927f;
    mageBodyA = new JObject3DX(models, 0x163);
    mageBodyA->AppendFrame(0x164);
    mageBodyA->AppendFrame(0x163);
    mageBodyA->AppendFrame(0x165);
    mageBodyA->SetPos(posA);
    mageBodyA->SetYaw(yaw);
    mageBodyA->UpdateWorldMatrix();
    mageWandA = new JObject3DX(models, 0x1b7);
    mageWandA->SetPos(posA);
    mageWandA->SetYaw(yaw);
    mageWandA->UpdateWorldMatrix();

    mageBodyB = new JObject3DX(models, 0x168);
    mageBodyB->AppendFrame(0x169);
    mageBodyB->AppendFrame(0x168);
    mageBodyB->AppendFrame(0x16a);
    mageBodyB->SetPos(posB);
    mageBodyB->SetYaw(yaw);
    mageBodyB->UpdateWorldMatrix();
    mageWandB = new JObject3DX(models, 0x1b7);
    mageWandB->SetPos(posB);
    mageWandB->SetYaw(yaw);
    mageWandB->UpdateWorldMatrix();

    shadowA = new JObject3D_Shadow(_app, 72.0f, 44.0f);
    shadowA->SetTexture(0xa3);
    shadowA->SetWorldPos(posA);
    shadowB = new JObject3D_Shadow(_app, 72.0f, 44.0f);
    shadowB->SetTexture(0xa3);
    shadowB->SetWorldPos(posB);
    StartFadeIn(0);
}

XEndingObject::~XEndingObject()
{
    delete camera; camera = nullptr;
    delete filmUpper; filmUpper = nullptr;
    delete filmLower; filmLower = nullptr;
    for (JSprite*& sprite : credit) { delete sprite; sprite = nullptr; }
    delete wallLeft; wallLeft = nullptr;
    delete wallRight; wallRight = nullptr;
    delete floor; floor = nullptr;
    delete mageBodyA; mageBodyA = nullptr;
    delete mageBodyB; mageBodyB = nullptr;
    delete mageWandA; mageWandA = nullptr;
    delete mageWandB; mageWandB = nullptr;
    delete shadowA; shadowA = nullptr;
    delete shadowB; shadowB = nullptr;
    DestroySurfaces(app, {0x2cb, 0x2ca, 0x2cc, 0x2cd, 0x2ce, 0x2cf});
}

void XEndingObject::ProcessFrame(DWORD frameCount)
{
    if (state == NON)
        return;
    tick += frameCount;
    localCounter += frameCount;
    textureOffset += 0.0005f * static_cast<float>(frameCount);
    app->GetDInput()->UpdateInputState();

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe)
            StartProcess(0);
        return;
    }
    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick >= 0xfe) {
            app->SetState(XApplication::START_LOGO);
            state = NON;
        }
        return;
    }

    // Credits wait at the end, then move into and out of the film aperture.
    if (creditIndex < 0) {
        if (tick >= 300) {
            creditIndex = 0;
            tick = 0;
            creditState = WAIT1;
        }
        return;
    }
    if (creditIndex > 3)
        return;
    if (creditState == WAIT1) {
        creditPosX = 0x334;
        if (tick >= 200) { tick = 0; creditState = APPEAR; }
    } else if (creditState == APPEAR) {
        creditPosX = 0x334 - static_cast<int>((static_cast<float>(tick) / 200.0f) * 900.0f);
        if (tick >= 200) {
            tick = 0;
            creditState = creditIndex == 3 ? WAIT_FOR_INPUT : WAIT2;
        }
    } else if (creditState == WAIT2) {
        creditPosX = 0x140;
        if (tick >= 500) { tick = 0; creditState = DISAPPEAR; }
    } else if (creditState == DISAPPEAR) {
        creditPosX = 0x140 - static_cast<int>((static_cast<float>(tick) / 200.0f) * 900.0f);
        if (tick >= 200) {
            ++creditIndex;
            tick = 0;
            creditState = creditIndex > 3 ? WAIT_FOR_INPUT : WAIT1;
        }
    } else if (creditState == WAIT_FOR_INPUT && ConfirmPressed(app)) {
        PlayMenuSound(app, 0xed);
        StartFadeOut(0);
    }
}

void XEndingObject::Render()
{
    if (state == NON)
        return;
    camera->DoSetTransform();
    const D3DMATRIX& view = camera->GetViewMatrix();
    if (wallLeft) {
        wallLeft->SetUV(0.0f, 1.0f, 0.0f, 1.0f, textureOffset);
        wallLeft->Render2(view);
    }
    if (wallRight) {
        wallRight->SetUV(0.0f, 1.0f, 0.0f, 1.0f, textureOffset);
        wallRight->Render2(view);
    }
    if (floor) {
        floor->SetUV(0.0f, 1.0f, 0.0f, 1.0f, textureOffset);
        floor->Render2(view);
    }
    if (shadowA) shadowA->Render();
    if (shadowB) shadowB->Render();
    if (mageWandA) mageWandA->Render();
    if (mageWandB) mageWandB->Render();

    const int frame = localCounter == 0
        ? 0 : static_cast<int>(((localCounter - 1) / 9 + 1) % 4);
    if (mageBodyA) {
        mageBodyA->SetCurrentFrame(frame);
        mageBodyA->Render();
    }
    if (mageBodyB) {
        mageBodyB->SetCurrentFrame(frame);
        mageBodyB->Render();
    }

    IDirectDrawSurface7* target = app->GetBackBuffer();
    const int width = app->GetScreenWidth();
    const int height = app->GetScreenHeight();
    DrawAt(filmUpper, target, 0, 0);
    DrawAt(filmLower, target, 0, height - filmLower->GetHeight());
    if (creditIndex >= 0 && creditIndex < 4)
        DrawAt(credit[creditIndex], target, creditPosX, height / 2 - 18);
    RenderFade();
}
#endif // !MAGEBROS_VULKAN_MENU_ONLY
