#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_map_object.hpp"
#include "recovered_settings.hpp"
#include "recovered_sprite.hpp"

#include <algorithm>
#include <array>

namespace {
constexpr WORD kShopSurfaceResources[] = {
    0x212, 0x214, 0x210, 0x216, 0x215, 0x211, 0x217,
    0x221, 0x213, 0x219, 0x21b, 0x21a, 0x21e, 0x21f, 0x220, 0x21d, 0x21c
};
constexpr int kShopSurfaceColorKeys[] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1
};

void DrawSprite(JSprite* sprite, IDirectDrawSurface7* surface, int x, int y) {
    if (!sprite) return;
    sprite->SetPosition(x, y);
    sprite->Draw(surface);
}

} // namespace

XShop::XShop(XGameObject* _game)
    : game(_game), localCounter(0), state(NON), pHero(nullptr), shopItem{},
      bmpHealPotion(nullptr), bmpMagicPotion(nullptr), bmpDoubleWand(nullptr),
      bmpTripleWand(nullptr), bmpSingleWandX(nullptr), bmpDoubleWandX(nullptr),
      bmpTripleWandX(nullptr), bmpShopBoard(nullptr), bmpShopKeeper(nullptr),
      bmpExit(nullptr), bmpMageIconA(nullptr), bmpMageIconB(nullptr),
      cursor(nullptr), cursorSmall(nullptr), textWandA(nullptr), textWandB(nullptr),
      textMagicLevelA(nullptr), textMagicLevelB(nullptr), textWandNames(nullptr),
      numMagicLevel(nullptr), back(nullptr), cursorPos(0), keyRightPressed(0),
      keyLeftPressed(0), keyUpPressed(0), keyDownPressed(0), keyButtonPressed(0) {
    JSurfaceList* surfaces = game->app->GetSurfaceList();
    for (unsigned int i = 0; i < sizeof(kShopSurfaceResources) /
                                    sizeof(kShopSurfaceResources[0]); ++i)
        (void)surfaces->CreateSurface(kShopSurfaceResources[i],
                                      kShopSurfaceColorKeys[i]);

    bmpHealPotion = new JSprite(surfaces, 0x212, 2);
    bmpMagicPotion = new JSprite(surfaces, 0x214, 2);
    bmpDoubleWand = new JSprite(surfaces, 0x210, 2);
    bmpTripleWand = new JSprite(surfaces, 0x216, 2);
    bmpSingleWandX = new JSprite(surfaces, 0x215, 2);
    bmpDoubleWandX = new JSprite(surfaces, 0x211, 2);
    bmpTripleWandX = new JSprite(surfaces, 0x217, 2);
    bmpShopBoard = new JSprite(surfaces, 0x221, 1);
    bmpShopKeeper = new JSprite(surfaces, 0x213, 1);
    bmpExit = new JSprite(surfaces, 0x219, 1);
    bmpMageIconA = new JSprite(surfaces, 0x1fd, 1);
    bmpMageIconB = new JSprite(surfaces, 0x1fe, 1);
    cursor = new JSprite(surfaces, 0x21b, 2);
    cursorSmall = new JSprite(surfaces, 0x21a, 2);
    textWandA = new JSprite(surfaces, 0x21e, 1);
    textWandB = new JSprite(surfaces, 0x21f, 1);
    textMagicLevelA = new JSprite(surfaces, 0x220, 1);
    textMagicLevelB = new JSprite(surfaces, 0x21d, 1);
    textWandNames = new JSprite(surfaces, 0x21c, 6);
    numMagicLevel = new JNumber(surfaces, 0xba, 10);
    numMagicLevel->SetNumDigits(1);
    back = new JObject3D_Particle(game->app, 300.0f, 140.0f);
    back->SetAlphaFactor(0.75f);
}

XShop::~XShop() {
    delete bmpHealPotion;
    delete bmpMagicPotion;
    delete bmpDoubleWand;
    delete bmpTripleWand;
    delete bmpSingleWandX;
    delete bmpDoubleWandX;
    delete bmpTripleWandX;
    delete bmpShopBoard;
    delete bmpShopKeeper;
    delete bmpExit;
    delete bmpMageIconA;
    delete bmpMageIconB;
    delete cursor;
    delete cursorSmall;
    delete textWandA;
    delete textWandB;
    delete textMagicLevelA;
    delete textMagicLevelB;
    delete textWandNames;
    delete numMagicLevel;
    delete back;

    JSurfaceList* surfaces = game->app->GetSurfaceList();
    for (WORD resource : kShopSurfaceResources)
        surfaces->DestroySurface(resource);
}

const XShop::STATE& XShop::GetState() const {
    return state;
}

void XShop::Reset() {
    shopItem[0] = {SHOPITEM_HEAL_POTION, bmpHealPotion, 20, 0};
    shopItem[1] = {SHOPITEM_MAGIC_POTION, bmpMagicPotion, 100, 0};

    const int world = game->app->GetLevelStatus().currentWorld;
    switch (world) {
    case 0:
        shopItem[2] = {SHOPITEM_SINGLE_WAND_X, bmpSingleWandX, 200, 0};
        shopItem[3] = {SHOPITEM_DOUBLE_WAND, bmpDoubleWand, 300, 0};
        break;
    case 1:
        shopItem[2] = {SHOPITEM_DOUBLE_WAND, bmpDoubleWand, 200, 0};
        shopItem[3] = {SHOPITEM_DOUBLE_WAND_X, bmpDoubleWandX, 300, 0};
        break;
    case 2:
        shopItem[2] = {SHOPITEM_DOUBLE_WAND_X, bmpDoubleWandX, 300, 0};
        shopItem[3] = {SHOPITEM_TRIPLE_WAND, bmpTripleWand, 400, 0};
        break;
    case 3:
        shopItem[2] = {SHOPITEM_TRIPLE_WAND, bmpTripleWand, 400, 0};
        shopItem[3] = {SHOPITEM_TRIPLE_WAND_X, bmpTripleWandX, 500, 0};
        break;
    default:
        shopItem[2] = {SHOPITEM_SINGLE_WAND_X, bmpSingleWandX, 200, 0};
        shopItem[3] = {SHOPITEM_DOUBLE_WAND, bmpDoubleWand, 300, 0};
        break;
    }

    pHero = nullptr;
    localCounter = 0;
    state = NON;
}

void XShop::Start(XHeroBase* hero) {
    pHero = hero;
    cursorPos = 4;
    localCounter = 0;
    state = FADEIN;
    for (XShopItem& item : shopItem)
        item.enabled = 1;
    _CheckEnabledItems();

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    back->SetWorldPos(MakeD3DVector(220.0f, 150.0f, lookAt.z));
}

void XShop::ProcessFrame(unsigned long frameCount) {
    if (state == NON) return;
    localCounter += frameCount;

    if (state == FADEIN) {
        if (localCounter >= 40) {
            localCounter = 0;
            state = PROCESS;
        }
        return;
    }
    if (state == FADEOUT) {
        if (localCounter >= 40) {
            localCounter = 0;
            state = NON;
        }
        return;
    }
    if (state != PROCESS) return;

    _UpdateInput();
    JDInput* input = game->app->GetDInput();
    if (input && input->GetKeyboardPressed(1)) {
        cursorPos = 4;
        keyButtonPressed = 1;
    }

    auto playMoveSound = [&]() {
        game->app->GetSoundList()->PlayMono(0xec, 1.0f, 0);
    };
    if (keyLeftPressed) {
        const int previous = cursorPos;
        if (cursorPos == 1) cursorPos = 0;
        else if (cursorPos == 3) cursorPos = 2;
        if (cursorPos != previous) playMoveSound();
    } else if (keyRightPressed) {
        const int previous = cursorPos;
        if (cursorPos == 0) cursorPos = 1;
        else if (cursorPos == 2) cursorPos = 3;
        if (cursorPos != previous) playMoveSound();
    }
    if (keyUpPressed) {
        const int previous = cursorPos;
        if (cursorPos == 2) cursorPos = 0;
        else if (cursorPos == 3) cursorPos = 1;
        if (cursorPos != previous) playMoveSound();
    } else if (keyDownPressed) {
        const int previous = cursorPos;
        if (cursorPos == 0) cursorPos = 2;
        else if (cursorPos == 1) cursorPos = 3;
        if (cursorPos != previous) playMoveSound();
    }

    if (!keyButtonPressed) return;
    if (cursorPos == 4) {
        game->app->GetSoundList()->PlayMono(0xed, 1.0f, 0);
        localCounter = 0;
        state = FADEOUT;
        return;
    }
    if (cursorPos < 0 || cursorPos >= 4 || !shopItem[cursorPos].enabled)
        return;

    XShopItem& item = shopItem[cursorPos];
    XHeroStatus& heroStatus = game->app->GetHeroStatus(pHero->IsHeroA());
    game->app->GetSoundList()->PlayMono(0xed, 1.0f, 0);
    switch (item.type) {
    case SHOPITEM_HEAL_POTION: ++heroStatus.life; break;
    case SHOPITEM_MAGIC_POTION: ++heroStatus.magicLevel; break;
    default: heroStatus.wandType = static_cast<signed char>(item.type); break;
    }
    pHero->UpdateMagicLevel();
    pHero->DecreaseGold(item.price);
    _CheckEnabledItems();
}

void XShop::_CheckEnabledItems() {
    if (!pHero) return;
    const XHeroStatus& heroStatus =
        game->app->GetHeroStatus(pHero->IsHeroA());
    for (XShopItem& item : shopItem) {
        if (heroStatus.gold < item.price)
            item.enabled = 0;
    }
    if (heroStatus.life >= 5) shopItem[0].enabled = 0;
    if (heroStatus.magicLevel >= 7) shopItem[1].enabled = 0;
    if (heroStatus.wandType == shopItem[2].type) shopItem[2].enabled = 0;
    if (heroStatus.wandType == shopItem[3].type) shopItem[3].enabled = 0;
}

void XShop::_UpdateInput() {
    JDInput* input = game->app->GetDInput();
    if (!input) {
        keyRightPressed = keyLeftPressed = keyUpPressed = 0;
        keyDownPressed = keyButtonPressed = 0;
        return;
    }

    const int heroA = pHero && pHero->IsHeroA();
    const int joystick = !RegInfo_GetDisableJoystick();
    const int joyNo = heroA ? 0 : 1;
    const int keyRight = heroA ? 0xcd : 0x20;
    const int keyLeft = heroA ? 0xcb : 0x1e;
    const int keyUp = heroA ? 0xc8 : 0x11;
    const int keyDown = heroA ? 0xd0 : 0x1f;
    keyRightPressed = input->GetKeyboardPressed(keyRight) ||
        (joystick && input->GetJoyDirPressed(joyNo, 1));
    keyLeftPressed = input->GetKeyboardPressed(keyLeft) ||
        (joystick && input->GetJoyDirPressed(joyNo, 3));
    keyUpPressed = input->GetKeyboardPressed(keyUp) ||
        (joystick && input->GetJoyDirPressed(joyNo, 0));
    keyDownPressed = input->GetKeyboardPressed(keyDown) ||
        (joystick && input->GetJoyDirPressed(joyNo, 2));

    const int keyButtonA = heroA ? 0x36 : 0x2a;
    const int keyButtonB = heroA ? 0x9d : 0x1d;
    keyButtonPressed = input->GetKeyboardPressed(keyButtonA) ||
        input->GetKeyboardPressed(keyButtonB) ||
        (joystick && (input->GetJoyButtonPressed(joyNo, 0) ||
                      input->GetJoyButtonPressed(joyNo, 1)));
}

void XShop::Render(IDirectDrawSurface7* surface) {
    if (state == NON || !surface || !pHero) return;

    float alpha = 1.0f;
    if (state == FADEIN) alpha = std::min(1.0f, localCounter / 40.0f);
    else if (state == FADEOUT) alpha = std::max(0.0f, 1.0f - localCounter / 40.0f);

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    back->SetWorldPos(MakeD3DVector(220.0f, 150.0f, lookAt.z));
    back->SetAlphaFactor(alpha * 0.75f);
    back->Render2(game->camera->GetViewMatrix());

    // The panel enters and leaves over a 40-frame interval. The original
    // 640x480 layout places the item cards in a two-by-two grid.
    const int slide = static_cast<int>((1.0f - alpha) * 50.0f);
    DrawSprite(bmpShopBoard, surface, 152, 48 - slide);
    DrawSprite(bmpShopKeeper, surface, 262, 57 - slide);
    DrawSprite(pHero->IsHeroA() ? bmpMageIconA : bmpMageIconB,
               surface, 430, 70 - slide);
    DrawSprite(pHero->IsHeroA() ? textWandA : textWandB,
               surface, 182, 132 - slide);
    DrawSprite(pHero->IsHeroA() ? textMagicLevelA : textMagicLevelB,
               surface, 350, 132 - slide);

    const int itemX[4] = {174, 302, 174, 302};
    const int itemY[4] = {204, 204, 294, 294};
    const int cursorFrame = (localCounter % 40) >= 20 ? 1 : 0;
    for (int i = 0; i < 4; ++i) {
        XShopItem& item = shopItem[i];
        if (item.pSprite) {
            item.pSprite->SetPosition(itemX[i], itemY[i] - slide);
            item.pSprite->SetCurrentFrame(item.enabled ? 0 : 1);
            item.pSprite->Draw(surface);
        }
        if (cursorPos == i) {
            cursor->SetPosition(itemX[i] - 12, itemY[i] - 12 - slide);
            cursor->SetCurrentFrame(cursorFrame);
            cursor->Draw(surface);
        }
    }

    DrawSprite(bmpExit, surface, 470, 380 - slide);
    if (cursorPos == 4) {
        cursorSmall->SetPosition(452, 366 - slide);
        cursorSmall->SetCurrentFrame(cursorFrame);
        cursorSmall->Draw(surface);
    }

    XHeroStatus& heroStatus = game->app->GetHeroStatus(pHero->IsHeroA());
    numMagicLevel->SetPosition(412, 143 - slide);
    numMagicLevel->SetNumber(static_cast<int>(heroStatus.magicLevel) + 1);
    numMagicLevel->Draw(surface);
    textWandNames->SetPosition(430, 178 - slide);
    textWandNames->SetCurrentFrame(heroStatus.wandType);
    textWandNames->Draw(surface);
}
