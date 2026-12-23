#include "recovered_enemy.hpp"

#include "recovered_bullet.hpp"
#include "recovered_map.hpp"
#include "recovered_object3d.hpp"
#include "recovered_platform.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr int kFireSlots = 30;
constexpr float kRadiansPerDegree = 0.0174532924f;
constexpr float kFireSpawnDistance = 20.0f;
constexpr float kFireSpawnHeight = 12.0f;
constexpr float kFireRadius = 8.0f;
constexpr float kSmallFireScale = 0.8f; // Original float at VA 0x004b6054.
constexpr float kFireHorizontalSpeed = 2.6f;
constexpr float kFireGravity = 0.06f;
constexpr unsigned int kFireGravityStartTime = 20;
constexpr float kFireFalloutHeight = -200.0f;
constexpr float kWaterSurfaceHeight = -38.0f;
constexpr float kWaterEffectBottom = -43.0f;
constexpr float kChaseAcquireOffset = 100.0f;
constexpr float kChaseRange = 200.0f;
constexpr float kChaseTurnPerFrame = 0.0279252678f;
constexpr float kNormalWandSpread = 0.1047197580f;
constexpr float kNormalWandWideSpread = 0.2094395161f;
constexpr float kChaseWandSpread = 0.1396263391f;
constexpr float kChaseWandWideSpread = 0.2792526782f;

int IsHeroA(XHeroBase* hero) {
    return hero != nullptr && hero->IsHeroA() != 0;
}

D3DVECTOR FireSpawnPosition(XHeroBase* hero, float angle) {
    D3DVECTOR position = hero->GetPos();
    position.x += std::sin(angle) * kFireSpawnDistance;
    position.y += kFireSpawnHeight;
    position.z += std::cos(angle) * kFireSpawnDistance;
    return position;
}

} // namespace

XHeroFireList::XHeroFireList(XGameObject* _game)
    : game(_game), fireArray{} {}

XHeroFireList::~XHeroFireList() { Empty(); }

void XHeroFireList::CreateFire(XHeroBase* hero) {
    const int heroA = IsHeroA(hero);
    const signed char wandType =
        game->app->GetHeroStatus(heroA).wandType;

    switch (wandType) {
    case 0: _WandNormal(hero); break;
    case 1: _WandNormal2(hero); break;
    case 2: _WandNormal3(hero); break;
    case 3: _WandChase(hero); break;
    case 4: _WandChase2(hero); break;
    case 5: _WandChase3(hero); break;
    default: break;
    }
}

void XHeroFireList::Create8Way(XHeroBase* hero) {
    for (int i = 0; i < 12; ++i) {
        const float angle =
            static_cast<float>(i * 30 + 15) * kRadiansPerDegree;
        _CreateFire_Normal(hero, angle, 1);
    }
}

void XHeroFireList::Empty() {
    for (XHeroFire*& fire : fireArray) {
        delete fire;
        fire = nullptr;
    }
}

void XHeroFireList::ProcessFrame() {
    for (XHeroFire*& fire : fireArray) {
        if (fire == nullptr)
            continue;

        fire->ProcessFrame();
        if (fire->GetState() == XHeroFire::NON) {
            delete fire;
            fire = nullptr;
        }
    }
}

void XHeroFireList::Render(const D3DMATRIX& viewMatrix) {
    for (XHeroFire* fire : fireArray) {
        if (fire != nullptr)
            fire->Render(viewMatrix);
    }
}

int XHeroFireList::GetNullIndex() const {
    for (int i = 0; i < kFireSlots; ++i) {
        if (fireArray[i] == nullptr)
            return i;
    }
    return -1;
}

void XHeroFireList::_CreateFire_Normal(XHeroBase* hero, float fireAngle,
                                       int isLarge) {
    const int index = GetNullIndex();
    if (index < 0)
        return;

    const D3DVECTOR spawnPosition = FireSpawnPosition(hero, fireAngle);
    fireArray[index] = new (std::nothrow)
        XHeroFire(game, spawnPosition, fireAngle, hero, isLarge);
}

void XHeroFireList::_CreateFire_Chase(XHeroBase* hero, float fireAngle,
                                      int isLarge) {
    const int index = GetNullIndex();
    if (index < 0)
        return;

    const D3DVECTOR spawnPosition = FireSpawnPosition(hero, fireAngle);
    fireArray[index] = new (std::nothrow)
        XHeroFire_Chase(game, spawnPosition, fireAngle, hero, isLarge);
}

void XHeroFireList::_WandNormal(XHeroBase* hero) {
    _CreateFire_Normal(hero, hero->GetYaw(), 1);
}

void XHeroFireList::_WandNormal2(XHeroBase* hero) {
    const float yaw = hero->GetYaw();
    _CreateFire_Normal(hero, NormaliseAngle(yaw + kNormalWandSpread), 1);
    _CreateFire_Normal(hero, NormaliseAngle(yaw - kNormalWandSpread), 1);
}

void XHeroFireList::_WandNormal3(XHeroBase* hero) {
    const float yaw = hero->GetYaw();
    _CreateFire_Normal(hero, yaw, 1);
    _CreateFire_Normal(hero,
                       NormaliseAngle(yaw + kNormalWandWideSpread), 0);
    _CreateFire_Normal(hero,
                       NormaliseAngle(yaw - kNormalWandWideSpread), 0);
}

void XHeroFireList::_WandChase(XHeroBase* hero) {
    _CreateFire_Chase(hero, hero->GetYaw(), 1);
}

void XHeroFireList::_WandChase2(XHeroBase* hero) {
    const float yaw = hero->GetYaw();
    _CreateFire_Chase(hero, NormaliseAngle(yaw + kChaseWandSpread), 1);
    _CreateFire_Chase(hero, NormaliseAngle(yaw - kChaseWandSpread), 1);
}

void XHeroFireList::_WandChase3(XHeroBase* hero) {
    const float yaw = hero->GetYaw();
    _CreateFire_Chase(hero, yaw, 1);
    _CreateFire_Chase(hero,
                      NormaliseAngle(yaw + kChaseWandWideSpread), 0);
    _CreateFire_Chase(hero,
                      NormaliseAngle(yaw - kChaseWandWideSpread), 0);
}

XHeroFire::XHeroFire(XGameObject* _game, const D3DVECTOR& _pos,
                     float _angle, XHeroBase* _ownerHero, int _large)
    : game(_game), ownerHero(_ownerHero), localTime(0), state(NON),
      pos(_pos), angle(_angle), verticalSpeed(0.0f), radius(kFireRadius),
      large(_large), sphere(nullptr), particle(nullptr) {
    if (game != nullptr && game->app != nullptr)
        particle = new (std::nothrow)
            JObject3D_Particle(game->app, 18.0f, 18.0f);

    if (large == 0) {
        if (particle != nullptr) {
            particle->Scale(MakeD3DVector(kSmallFireScale, kSmallFireScale,
                                         kSmallFireScale));
        }
        radius *= kSmallFireScale;
    }

    if (particle != nullptr) {
        particle->SetTexture(IsHeroA(ownerHero) ? 0x015c : 0x0184);
    }

    if (game != nullptr && game->app != nullptr)
        sphere = new (std::nothrow) XCollideSphere(game->app, radius);

    state = MOVE;
}

XHeroFire::~XHeroFire() {
    delete particle;
    particle = nullptr;
    delete sphere;
    sphere = nullptr;
}

const XHeroFire::STATE& XHeroFire::GetState() const { return state; }
const float& XHeroFire::GetRadius() const { return radius; }
const D3DVECTOR& XHeroFire::GetPos() const { return pos; }
XHeroBase* XHeroFire::GetOwnerHero() const { return ownerHero; }

void XHeroFire::Render(const D3DMATRIX& viewMatrix) {
    if (state == NON)
        return;

    if (particle != nullptr) {
        particle->SetWorldPos(pos);
        particle->Render2(viewMatrix);
    }
    if (sphere != nullptr) {
        sphere->SetPos(pos);
        sphere->Render();
    }
}

void XHeroFire::ProcessFrame() {
    ++localTime;
    if (state != MOVE)
        return;

    const D3DVECTOR previousPosition = pos;
    pos.x += std::sin(angle) * kFireHorizontalSpeed;
    pos.z += std::cos(angle) * kFireHorizontalSpeed;
    if (localTime > kFireGravityStartTime) {
        verticalSpeed -= kFireGravity;
        pos.y += verticalSpeed;
    }

    if ((localTime & 1u) == 0 && game != nullptr &&
        game->particleList != nullptr) {
        game->particleList->CreateHeroFireSmoke(pos, IsHeroA(ownerHero), large);
    }

    if (game->map->IsBlockedFloat(pos.x, pos.z, pos.y) ||
        game->heroA->CollisionCheck(pos) ||
        game->heroB->CollisionCheck(pos) ||
        game->staticObjList->CollisionCheck_Fire(pos) ||
        game->platformList->CollisionCheck(pos) ||
        game->enemyList->CollisionCheck_Fire(*this) ||
        game->bulletList->CollisionCheck_Fire(*this) ||
        game->candleList->CollisionCheck(pos) ||
        (game->boss != nullptr && game->boss->CollisionCheck_Fire(*this))) {
        if (game->particleList != nullptr)
            game->particleList->CreateHeroFireFlash(
                previousPosition, IsHeroA(ownerHero), large);
        state = NON;
        return;
    }

    if (game->torchList->CollisionCheck_Fire(*this)) {
        state = NON;
        return;
    }

    if (pos.y < kFireFalloutHeight) {
        state = NON;
        return;
    }

    if (game->map->UseWater() && pos.y < kWaterSurfaceHeight) {
        if (pos.y > kWaterEffectBottom && game->particleList != nullptr) {
            D3DVECTOR waterPosition = pos;
            waterPosition.y = kWaterSurfaceHeight;
            game->particleList->CreateWaterWave(waterPosition, 0, 1);
        }
        state = NON;
    }
}

XHeroFire_Chase::XHeroFire_Chase(XGameObject* _game,
                                 const D3DVECTOR& _pos, float _angle,
                                 XHeroBase* _ownerHero, int _large)
    : XHeroFire(_game, _pos, _angle, _ownerHero, _large),
      targetEnemy(nullptr), targetBoss(nullptr) {
    const D3DVECTOR ahead = MakeD3DVector(
        pos.x + std::sin(angle) * kChaseAcquireOffset, pos.y,
        pos.z + std::cos(angle) * kChaseAcquireOffset);
    if (game != nullptr && game->enemyList != nullptr)
        targetEnemy = game->enemyList->GetClosestEnemy(ahead, kChaseRange);

    if (targetEnemy == nullptr && game != nullptr && game->boss != nullptr &&
        game->boss->GetLiveState() == XBossBase::NORMAL &&
        std::fabs(game->boss->GetPos().z - pos.z) < kChaseRange) {
        targetBoss = game->boss;
    }
}

XHeroFire_Chase::~XHeroFire_Chase() = default;

void XHeroFire_Chase::ProcessFrame() {
    if (localTime > 10) {
        if (targetEnemy != nullptr) {
            const float desiredAngle = FindDirectionXZ(pos, targetEnemy->GetPos());
            angle = MakeAngleCloseTo_Constant(
                angle, desiredAngle, kChaseTurnPerFrame);
        } else if (targetBoss != nullptr) {
            const float desiredAngle = FindDirectionXZ(pos, targetBoss->GetPos());
            angle = MakeAngleCloseTo_Constant(
                angle, desiredAngle, kChaseTurnPerFrame);
        }
    }
    XHeroFire::ProcessFrame();
}

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XHeroFire) == 56, "PDB XHeroFire");
static_assert(sizeof(XHeroFire_Chase) == 64, "PDB XHeroFire_Chase");
static_assert(sizeof(XHeroFireList) == 128, "PDB XHeroFireList");
#endif
