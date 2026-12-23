#include "recovered_application.hpp"
#include "recovered_enemy.hpp"
#include "recovered_map_object.hpp"
#include "recovered_sprite.hpp"

#include <array>

namespace {

constexpr std::array<WORD, 19> kStatusSurfaceResources = {
    0x0b9, 0x1a1, 0x20f, 0x1a3, 0x1a2, 0x199, 0x19a,
    0x19b, 0x19c, 0x19d, 0x19e, 0x230, 0x231, 0x1a0,
    0x20e, 0x19f, 0x1fd, 0x1fe, 0x0ba
};

void DrawSprite(JSprite* sprite, IDirectDrawSurface7* surface) {
    if (sprite) sprite->Draw(surface);
}

void DrawMagicRow(JSprite* label, JSprite* led, const XHeroStatus& status,
                  XHeroBase* hero, IDirectDrawSurface7* surface) {
    DrawSprite(label, surface);
    if (!label || !led) return;

    int x = label->GetPosIntX() + label->GetWidth() + 4;
    const int y = label->GetPosIntY() + 2;
    const bool heroIsDead = hero &&
        hero->GetLiveState() == XHeroBase::DEAD;
    for (int i = 0; i < 10; ++i) {
        led->SetPosition(x, y);
        led->SetCurrentFrame(!heroIsDead && i < status.magicPoint ? 1 : 0);
        led->Draw(surface);
        x += led->GetWidth() / 4;
    }
}

void DrawLifeRow(JSprite* label, JSprite* heart, const XHeroStatus& status,
                 XHeroBase* hero, IDirectDrawSurface7* surface) {
    DrawSprite(label, surface);
    if (!label || !heart) return;

    int x = label->GetPosIntX() + label->GetWidth() + 4;
    const int y = label->GetPosIntY() + 1;
    if (hero && hero->GetLiveState() == XHeroBase::DEAD) return;
    for (int i = 0; i < status.life; ++i) {
        heart->SetPosition(x, y);
        heart->SetCurrentFrame(1);
        heart->Draw(surface);
        x += heart->GetWidth() / 2 - 6;
    }
}

} // namespace

XStatusDisplay::XStatusDisplay(XApplication* _app)
    : app(_app), game(nullptr), localCounter(0), textLevel(nullptr),
      textTorch(nullptr), textBoss(nullptr), textDash(nullptr), textSlash(nullptr),
      textGoldA(nullptr), textGoldB(nullptr), textLifeA(nullptr), textLifeB(nullptr),
      textMagicA(nullptr), textMagicB(nullptr), bmpHeart(nullptr),
      bmpHeartBoss(nullptr), bmpMagicLED(nullptr), bmpMageIconA(nullptr),
      bmpMageIconB(nullptr), numWorld(nullptr), numLevel(nullptr),
      numLitTorch(nullptr), numMaxTorch(nullptr), numGoldA(nullptr),
      numGoldB(nullptr), lostGoldTimerA(0), lostGoldTimerB(0),
      textLostGoldA(nullptr), textLostGoldB(nullptr), numLostGoldA(nullptr),
      numLostGoldB(nullptr) {
    JSurfaceList* surfaces = app->GetSurfaceList();
    for (WORD resource : kStatusSurfaceResources)
        (void)surfaces->CreateSurface(resource, 1);

    textLevel = new JSprite(surfaces, 0x0b9, 1);
    textTorch = new JSprite(surfaces, 0x1a1, 1);
    textBoss = new JSprite(surfaces, 0x20f, 1);
    textDash = new JSprite(surfaces, 0x1a3, 1);
    textSlash = new JSprite(surfaces, 0x1a2, 1);
    textGoldA = new JSprite(surfaces, 0x199, 1);
    textGoldB = new JSprite(surfaces, 0x19a, 1);
    textLifeA = new JSprite(surfaces, 0x19b, 1);
    textLifeB = new JSprite(surfaces, 0x19c, 1);
    textMagicA = new JSprite(surfaces, 0x19d, 1);
    textMagicB = new JSprite(surfaces, 0x19e, 1);
    textLostGoldA = new JSprite(surfaces, 0x230, 1);
    textLostGoldB = new JSprite(surfaces, 0x231, 1);
    bmpHeart = new JSprite(surfaces, 0x1a0, 4);
    bmpHeartBoss = new JSprite(surfaces, 0x20e, 4);
    bmpMagicLED = new JSprite(surfaces, 0x19f, 2);
    bmpMageIconA = new JSprite(surfaces, 0x1fd, 1);
    bmpMageIconB = new JSprite(surfaces, 0x1fe, 1);

    numWorld = new JNumber(surfaces, 0x0ba, 10);
    numLevel = new JNumber(surfaces, 0x0ba, 10);
    numLitTorch = new JNumber(surfaces, 0x0ba, 10);
    numMaxTorch = new JNumber(surfaces, 0x0ba, 10);
    numGoldA = new JNumber(surfaces, 0x0ba, 10);
    numGoldB = new JNumber(surfaces, 0x0ba, 10);
    numLostGoldA = new JNumber(surfaces, 0x0ba, 10);
    numLostGoldB = new JNumber(surfaces, 0x0ba, 10);

    numWorld->SetNumDigits(1);
    numLevel->SetNumDigits(2);
    numLitTorch->SetNumDigits(2);
    numMaxTorch->SetNumDigits(2);
    numGoldA->SetNumDigits(4);
    numGoldB->SetNumDigits(4);
    numLostGoldA->SetNumDigits(3);
    numLostGoldB->SetNumDigits(3);

    int x = 8;
    constexpr int topY = 4;
    textLevel->SetPosition(x, topY);
    x += textLevel->GetWidth() + 4;
    numWorld->SetPosition(x, topY);
    x += numWorld->GetWidth();
    textDash->SetPosition(x, topY);
    x += textDash->GetWidth() / 3;
    numLevel->SetPosition(x, topY);

    const int rowY = textLevel->GetHeight() + 10;
    x = 8;
    textTorch->SetPosition(x, rowY);
    x += textTorch->GetWidth() + 4;
    numLitTorch->SetPosition(x, rowY);
    x += numLitTorch->GetWidth();
    textSlash->SetPosition(x, rowY);
    x += textSlash->GetWidth() / 3;
    numMaxTorch->SetPosition(x, rowY);
    textBoss->SetPosition(8, rowY);

    bmpMageIconA->SetPosition(0x1c2, topY);
    textLifeA->SetPosition(0x1ec, topY);
    int heroAY = topY + textLifeA->GetHeight() + 2;
    textGoldA->SetPosition(0x1ec, heroAY);
    numGoldA->SetPosition(0x1ec + textGoldA->GetWidth() + 4, heroAY);
    heroAY += textGoldA->GetHeight() + 2;
    textMagicA->SetPosition(0x1ec, heroAY);

    bmpMageIconB->SetPosition(0x104, topY);
    textLifeB->SetPosition(0x12e, topY);
    int heroBY = topY + textLifeB->GetHeight() + 2;
    textGoldB->SetPosition(0x12e, heroBY);
    numGoldB->SetPosition(0x12e + textGoldB->GetWidth() + 4, heroBY);
    heroBY += textGoldB->GetHeight() + 2;
    textMagicB->SetPosition(0x12e, heroBY);

    textLostGoldA->SetCenterPos(0x140, 0x0f0);
    numLostGoldA->SetPosition(textLostGoldA->GetPosIntX() + 0xc6,
                              textLostGoldA->GetPosIntY() + 10);
    textLostGoldB->SetCenterPos(0x140, 0x10b);
    numLostGoldB->SetPosition(textLostGoldB->GetPosIntX() + 0xc6,
                              textLostGoldB->GetPosIntY() + 10);
}

XStatusDisplay::~XStatusDisplay() {
    delete textLevel;
    delete textTorch;
    delete textBoss;
    delete textDash;
    delete textSlash;
    delete textGoldA;
    delete textGoldB;
    delete textLifeA;
    delete textLifeB;
    delete textMagicA;
    delete textMagicB;
    delete bmpHeart;
    delete bmpHeartBoss;
    delete bmpMagicLED;
    delete bmpMageIconA;
    delete bmpMageIconB;
    delete numWorld;
    delete numLevel;
    delete numLitTorch;
    delete numMaxTorch;
    delete numGoldA;
    delete numGoldB;
    delete textLostGoldA;
    delete textLostGoldB;
    delete numLostGoldA;
    delete numLostGoldB;

    if (app) {
        JSurfaceList* surfaces = app->GetSurfaceList();
        for (WORD resource : kStatusSurfaceResources)
            surfaces->DestroySurface(resource);
    }
}

void XStatusDisplay::InitForSelLevel() {
    game = nullptr;
    lostGoldTimerA = 0;
    lostGoldTimerB = 0;
    localCounter = 0;
}

void XStatusDisplay::InitForGame(XGameObject* _game) {
    game = _game;
    lostGoldTimerA = 0;
    lostGoldTimerB = 0;
    localCounter = 0;
}

void XStatusDisplay::Reset() {
    lostGoldTimerA = 0;
    lostGoldTimerB = 0;
    localCounter = 0;
}

void XStatusDisplay::ShowLostGoldMessage(int isHeroA, int gold) {
    if (isHeroA) {
        lostGoldTimerA = 500;
        numLostGoldA->SetNumber(gold);
    } else {
        lostGoldTimerB = 500;
        numLostGoldB->SetNumber(gold);
    }
}

void XStatusDisplay::ProcessFrame() {
    ++localCounter;
    if (lostGoldTimerA > 0) --lostGoldTimerA;
    if (lostGoldTimerB > 0) --lostGoldTimerB;
}

void XStatusDisplay::Render(IDirectDrawSurface7* surface) {
    const int blinkFrame = static_cast<int>((localCounter >> 4) % 4);
    DrawSprite(textLevel, surface);
    DrawSprite(textDash, surface);

    XLevelStatus& level = app->GetLevelStatus();
    numWorld->SetNumber(static_cast<int>(level.currentWorld) + 1);
    numWorld->Draw(surface);
    numLevel->SetNumber(static_cast<int>(level.currentLevel) + 1);
    numLevel->Draw(surface);

    if (game) {
        if (!game->boss) {
            DrawSprite(textTorch, surface);
            DrawSprite(textSlash, surface);
            numLitTorch->SetNumber(game->torchList->GetLitTorch());
            numLitTorch->Draw(surface);
            numMaxTorch->SetNumber(game->torchList->GetNumTorch());
            numMaxTorch->Draw(surface);
        } else {
            DrawSprite(textBoss, surface);
            int x = textBoss->GetPosIntX() + textBoss->GetWidth() + 4;
            const int y = textBoss->GetPosIntY() + 1;
            for (int i = 0; i < game->boss->GetHealthMain(); ++i) {
                bmpHeartBoss->SetPosition(x, y);
                bmpHeartBoss->SetCurrentFrame(blinkFrame);
                bmpHeartBoss->Draw(surface);
                x += bmpHeartBoss->GetWidth() / 2 - 8;
            }
        }
    }

    const XHeroStatus& heroStatusA = app->GetHeroStatus(1);
    DrawSprite(bmpMageIconA, surface);
    DrawSprite(textGoldA, surface);
    numGoldA->SetNumber(heroStatusA.gold);
    numGoldA->Draw(surface);
    DrawLifeRow(textLifeA, bmpHeart, heroStatusA,
                game ? static_cast<XHeroBase*>(game->heroA) : nullptr, surface);

    if (game)
        DrawMagicRow(textMagicA, bmpMagicLED, heroStatusA, game->heroA, surface);

    if (!app->singlePlayer) {
        const XHeroStatus& heroStatusB = app->GetHeroStatus(0);
        DrawSprite(bmpMageIconB, surface);
        DrawSprite(textGoldB, surface);
        numGoldB->SetNumber(heroStatusB.gold);
        numGoldB->Draw(surface);
        DrawLifeRow(textLifeB, bmpHeart, heroStatusB,
                    game ? static_cast<XHeroBase*>(game->heroB) : nullptr, surface);

        if (game)
            DrawMagicRow(textMagicB, bmpMagicLED, heroStatusB, game->heroB, surface);
    }

    if (lostGoldTimerB > 0) {
        DrawSprite(textLostGoldB, surface);
        numLostGoldB->Draw(surface);
    }
    if (lostGoldTimerA > 0) {
        DrawSprite(textLostGoldA, surface);
        numLostGoldA->Draw(surface);
    }
}
