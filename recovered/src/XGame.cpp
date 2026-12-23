#include "recovered_application.hpp"
#ifndef MAGEBROS_VULKAN_MENU_ONLY
#include "recovered_bullet.hpp"
#include "recovered_camera.hpp"
#include "recovered_coin.hpp"
#include "recovered_enemy.hpp"
#include "recovered_map.hpp"
#include "recovered_map_object.hpp"
#include "recovered_map_support.hpp"
#include "recovered_particle.hpp"
#include "recovered_platform.hpp"
#endif
#include "recovered_services.hpp"
#include "recovered_sprite.hpp"
#include "recovered_standard.hpp"

#include <limits>

XProcessObject::XProcessObject(XApplication* _app)
    : app(_app), state(NON), tick(0), black{}, processType(0) {
    JSurfaceList* surfaces = app->GetSurfaceList();
    for (JSprite*& sprite : black)
        sprite = new JSprite(surfaces, 0x1f7, 1);
}

XProcessObject::~XProcessObject() {
    for (JSprite*& sprite : black) {
        delete sprite;
        sprite = nullptr;
    }
}

void XProcessObject::ProcessFrame(DWORD) {}

void XProcessObject::Render() {}

void XProcessObject::StartFadeIn(int _processType) {
    for (int i = 0; i < 30; ++i) {
        black[i]->SetPosition(0, i << 4);
        black[i]->SetDrawSize(0x280, 0x10);
    }
    processType = _processType;
    state = FADEIN;
    tick = 0;
}

void XProcessObject::StartFadeOut(int _processType) {
    for (int i = 0; i < 30; ++i) {
        black[i]->SetPosition(0, i << 4);
        black[i]->SetDrawSize(0x280, 0);
    }
    processType = _processType;
    state = FADEOUT;
    tick = 0;
}

void XProcessObject::StartProcess(int _processType) {
    processType = _processType;
    state = PROCESS;
    tick = 0;
}

void XProcessObject::ProcessFadeIn() {
    const long progress = GetMaxI(0, static_cast<long>(tick) - 20);
    for (int i = 0; i < 30; ++i) {
        const long elapsed = progress - i * 5;
        const long pixels = elapsed > 0 ? GetMinI(64, elapsed) / 4 : 0;
        black[i]->SetPosition(0, (i << 4) + static_cast<int>(pixels));
        black[i]->SetDrawSize(0x280, 0x10 - static_cast<int>(pixels));
    }
}

void XProcessObject::ProcessFadeOut() {
    const long progress = GetMaxI(0, static_cast<long>(tick) - 20);
    for (int i = 0; i < 30; ++i) {
        const long elapsed = progress - i * 5;
        const long pixels = elapsed > 0 ? GetMinI(64, elapsed) / 4 : 0;
        black[i]->SetDrawSize(0x280, static_cast<int>(pixels));
    }
}

void XProcessObject::RenderFade() {
    if (state != FADEIN && state != FADEOUT)
        return;
    IDirectDrawSurface7* backBuffer = app->GetBackBuffer();
    for (JSprite* sprite : black)
        sprite->Draw(backBuffer);
}

#ifndef MAGEBROS_VULKAN_MENU_ONLY
namespace {
void StartLevelCompletionTransition(XGameObject* game) {
    XLevelStatus& level = game->app->GetLevelStatus();
    if (!level.IsLastLevel()) {
        game->StartProcess(1);
    } else if (!level.IsLastWorld()) {
        game->StartProcess(2);
    } else {
        game->StartProcess(3);
    }
}
}

XGameObject::XGameObject(XApplication* _app)
    : XProcessObject(_app), camera(nullptr), map(nullptr), water(nullptr),
      shop(nullptr), heroA(nullptr), heroB(nullptr), enemyList(nullptr),
      coinList(nullptr), torchList(nullptr), platformList(nullptr),
      staticObjList(nullptr), candleList(nullptr), heroFireList(nullptr),
      bulletList(nullptr), particleList(nullptr), boss(nullptr), barrelCount(0) {
    camera = new XCamera(app);
    water = new XWater(this);
    shop = new XShop(this);
    heroA = new XHeroA(this);
    heroB = new XHeroB(this);
    enemyList = new XEnemyList(this);
    coinList = new XCoinList(this);
    torchList = new XTorchList(this);
    platformList = new XPlatformList(this);
    staticObjList = new XStaticObjList(this);
    candleList = new XCandleList(this);
    heroFireList = new XHeroFireList(this);
    bulletList = new XBulletList(this);
    particleList = new XParticleList(this);

    if (app->singlePlayer) {
        heroA->SetStartPos(MakeD3DVector(100.0f, 0.0f, 60.0f));
    } else {
        heroA->SetStartPos(MakeD3DVector(60.0f, 0.0f, 60.0f));
        heroB->SetStartPos(MakeD3DVector(140.0f, 0.0f, 60.0f));
    }
    app->GetStatusDisplay()->InitForGame(this);
    InitLevel();
}

XGameObject::~XGameObject() {
    // The original destructor releases these in field order.
    delete camera; camera = nullptr;
    delete map; map = nullptr;
    delete water; water = nullptr;
    delete shop; shop = nullptr;
    delete heroA; heroA = nullptr;
    delete heroB; heroB = nullptr;
    delete enemyList; enemyList = nullptr;
    delete coinList; coinList = nullptr;
    delete torchList; torchList = nullptr;
    delete platformList; platformList = nullptr;
    delete staticObjList; staticObjList = nullptr;
    delete candleList; candleList = nullptr;
    delete heroFireList; heroFireList = nullptr;
    delete bulletList; bulletList = nullptr;
    delete particleList; particleList = nullptr;
    delete boss; boss = nullptr;
}

void XGameObject::ProcessFrame(DWORD frameCount) {
    if (state == NON)
        return;

    tick += frameCount;
    app->GetDInput()->UpdateInputState();

    if (state == FADEIN) {
        ProcessFadeIn();
        if (tick >= 0xfe)
            StartProcess(0);
        return;
    }

    if (state == FADEOUT) {
        ProcessFadeOut();
        if (tick < 0xfe)
            return;

        switch (processType) {
        case 0:
            app->SetState(XApplication::START_SELLEVEL);
            state = NON;
            break;
        case 1:
            app->GetLevelStatus().IncreaseLevel();
            InitLevel();
            break;
        case 2:
            app->GetLevelStatus().IncreaseWorld();
            app->SetState(XApplication::START_SELLEVEL);
            state = NON;
            break;
        case 3:
            app->GetLevelStatus().IncreaseWorld();
            app->SetState(XApplication::START_ENDING);
            state = NON;
            break;
        default:
            break;
        }
        app->DoSaveData();
        return;
    }

    if (state != PROCESS)
        return;

    if (processType == 0) {
        const XHeroBase::LIVESTATE heroAState = heroA->GetLiveState();
        const XHeroBase::LIVESTATE heroBState = heroB->GetLiveState();
        if (app->singlePlayer) {
            if (heroAState == XHeroBase::COMPLETED) {
                StartLevelCompletionTransition(this);
            } else if (heroAState == XHeroBase::DEAD) {
                StartProcess(4);
            }
        } else if ((heroAState == XHeroBase::COMPLETED &&
                    (heroBState == XHeroBase::COMPLETED ||
                     heroBState == XHeroBase::DEAD)) ||
                   (heroAState == XHeroBase::DEAD &&
                    heroBState == XHeroBase::COMPLETED)) {
            StartLevelCompletionTransition(this);
        } else if (heroAState == XHeroBase::DEAD &&
                   heroBState == XHeroBase::DEAD) {
            StartProcess(4);
        }
    }

    if (app->GetDInput()->GetActionPressed(0,::magebros::vulkan::GameAction::Back) ||
        app->GetDInput()->GetActionPressed(1,::magebros::vulkan::GameAction::Back)) {
        if (heroA->GetLiveState() == XHeroBase::NORMAL)
            heroA->StartDying();
        if (heroB->GetLiveState() == XHeroBase::NORMAL)
            heroB->StartDying();
    }

    if ((processType >= 1 && processType <= 3 && tick > 200) ||
        (processType == 4 && tick > 300)) {
        StartFadeOut(processType == 4 ? 0 : processType);
    }

    if (shop->GetState() == XShop::NON) {
        for (DWORD i = 0; i < frameCount; ++i) {
            app->GetStatusDisplay()->ProcessFrame();
            map->ProcessFrame();
            water->ProcessFrame();
            particleList->ProcessFrame();
            heroFireList->ProcessFrame();
            bulletList->ProcessFrame();
            heroA->ProcessFrame(*heroB);
            heroB->ProcessFrame(*heroA);
            enemyList->ProcessFrame();
            if (boss)
                boss->ProcessFrame();
            coinList->ProcessFrame();
            torchList->ProcessFrame();
            platformList->ProcessFrame();
            staticObjList->ProcessFrame();
            candleList->ProcessFrame();
            camera->ProcessFrame(this);
        }
    } else {
        for (DWORD i = 0; i < frameCount; ++i) {
            app->GetStatusDisplay()->ProcessFrame();
            camera->ProcessFrame(this);
        }
        shop->ProcessFrame(frameCount);
    }
}

void XGameObject::Render() {
    if (state == NON)
        return;

    camera->DoSetTransform();
    map->Render();
    heroA->Render();
    heroB->Render();
    coinList->Render();
    torchList->Render();
    platformList->Render();
    staticObjList->Render();
    candleList->Render();
    bulletList->Render();
    enemyList->Render();
    if (boss)
        boss->Render();
    water->Render();
    particleList->Render(camera->GetViewMatrix());
    heroFireList->Render(camera->GetViewMatrix());

    IDirectDrawSurface7* backBuffer = app->GetBackBuffer();
    app->GetStatusDisplay()->Render(backBuffer);
    if (shop->GetState() != XShop::NON)
        shop->Render(backBuffer);
    RenderFade();
}

void XGameObject::InitLevel() {
    water->Deinit();
    enemyList->Empty();
    coinList->Empty();
    torchList->Empty();
    platformList->Empty();
    staticObjList->Empty();
    candleList->Empty();
    heroFireList->Empty();
    bulletList->Empty();
    particleList->Empty();

    delete boss;
    boss = nullptr;
    delete map;
    map = new XMap(this, GetMapResId(this));

    if (map->UseWater())
        water->Init();
    shop->Reset();
    heroA->Reset();
    if (!app->singlePlayer)
        heroB->Reset();
    camera->ResetForGame(this);
    app->GetStatusDisplay()->Reset();

    if (boss) {
        app->GetMidiList()->Play(5);
    } else {
        switch (app->GetLevelStatus().currentWorld) {
        case 0: app->GetMidiList()->Play(1); break;
        case 1: app->GetMidiList()->Play(2); break;
        case 2: app->GetMidiList()->Play(3); break;
        case 3: app->GetMidiList()->Play(4); break;
        default: break;
        }
    }
    StartFadeIn(0);
}

XHeroBase* XGameObject::GetCloserHero(const D3DVECTOR& refPos) const {
    float distanceA = std::numeric_limits<float>::max();
    float distanceB = std::numeric_limits<float>::max();
    if (heroA->GetLiveState() == XHeroBase::NORMAL)
        distanceA = ApproxDistance(refPos, heroA->GetPos());
    if (heroB->GetLiveState() == XHeroBase::NORMAL)
        distanceB = ApproxDistance(refPos, heroB->GetPos());
    if (distanceA > distanceB)
        return heroB;
    return heroA;
}

float XGameObject::FindDistanceToCloserHero(const D3DVECTOR& refPos) const {
    float distanceA = std::numeric_limits<float>::max();
    float distanceB = std::numeric_limits<float>::max();
    if (heroA->GetLiveState() == XHeroBase::NORMAL)
        distanceA = ApproxDistance(refPos, heroA->GetPos());
    if (heroB->GetLiveState() == XHeroBase::NORMAL)
        distanceB = ApproxDistance(refPos, heroB->GetPos());
    return distanceA > distanceB ? distanceB : distanceA;
}

float XGameObject::FindDistanceToCloserHeroXZ(const D3DVECTOR& refPos) const {
    float distanceA = std::numeric_limits<float>::max();
    float distanceB = std::numeric_limits<float>::max();
    if (heroA->GetLiveState() == XHeroBase::NORMAL)
        distanceA = ApproxDistanceXZ(refPos, heroA->GetPos());
    if (heroB->GetLiveState() == XHeroBase::NORMAL)
        distanceB = ApproxDistanceXZ(refPos, heroB->GetPos());
    return distanceA > distanceB ? distanceB : distanceA;
}

float XGameObject::FindDirToCloserHero(const D3DVECTOR& refPos) const {
    return FindDirectionXZ(refPos, GetCloserHero(refPos)->GetPos());
}
#endif // !MAGEBROS_VULKAN_MENU_ONLY
