#include "recovered_enemy.hpp"

#include "recovered_bullet.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cfloat>
#include <cmath>

namespace {
constexpr float kPi = 3.1415927410125732f;
constexpr float kHalfPi = 1.5707963705062866f;
constexpr float kTwoPi = 6.2831854820251465f;
constexpr float kDegreesToRadians = 0.01745329238474369f;
}

XBossBase::XBossBase(XGameObject* _game, const D3DVECTOR& _pos)
    : game(_game), liveState(NON), localCounter(0), startPos(_pos), pos(_pos),
      dir(0.0f), roll(0.0f), pitch(0.0f), yaw(0.0f), scale(1.0f),
      healthMain(0), healthMainMax(10), healthSub(0), healthSubMax(0),
      frame(0), damageCounter(0), damagable(1), battleStarted(0),
      explodeCenterPos(_pos), explodeRadius(0.0f), model(nullptr),
      shadow(nullptr), collideBox(nullptr) {
    healthMain = healthMainMax;
}

XBossBase::~XBossBase() {
    delete model;
    model = nullptr;
    delete shadow;
    shadow = nullptr;
    delete collideBox;
    collideBox = nullptr;
}

const XBossBase::LIVESTATE& XBossBase::GetLiveState() const {
    return liveState;
}

const D3DVECTOR& XBossBase::GetPos() const { return pos; }

const int& XBossBase::GetHealthMain() const { return healthMain; }

int XBossBase::BossDefeated() const {
    return liveState == NON && localCounter > 500;
}

void XBossBase::Render() {
    if (liveState == NON || liveState == DEAD)
        return;

    model->SetCurrentFrame(frame);
    model->Render();
    if (shadow != nullptr) {
        shadow->SetScale(scale);
        shadow->SetPosXZ(pos);
        shadow->Render();
    }
    if (collideBox != nullptr)
        collideBox->Render();
}

void XBossBase::ProcessFrame() {
    ++localCounter;
    if (liveState == NON)
        return;

    _CheckBattleStarted();
    _ProcessDamage();
    if (liveState != DEAD)
        return;

    if (localCounter == 1)
        game->particleList->CreateEnemyExplode(explodeCenterPos, 1);

    D3DVECTOR particlePos = explodeCenterPos;
    if ((localCounter % 5) == 1) {
        const float radius = RandomF(0.2f, 1.0f) * explodeRadius;
        const float azimuth = UnitRand() * kTwoPi;
        const float elevation = UnitRand() * kPi - kHalfPi;
        const float horizontal = radius * std::cos(elevation);
        particlePos.x += std::sin(azimuth) * horizontal;
        particlePos.y += std::sin(elevation) * radius;
        particlePos.z += std::cos(azimuth) * horizontal;
        game->particleList->CreateEnemyExplode(particlePos, 0);
    }

    if ((localCounter % 15) == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x026b, particlePos.z, lookAt.z);
    }

    if (localCounter >= 300) {
        game->app->GetSoundList()->PlayMono(0x027c, 1.0f, 0);
        localCounter = 0;
        liveState = NON;
    }
}

int XBossBase::CollisionCheck_Fire(const XHeroFire& fire) {
    if (scale <= 0.0f || liveState != NORMAL)
        return 0;

    const D3DVECTOR& firePos = fire.GetPos();
    const float fireRadius = fire.GetRadius();
    const float reach = collideBox->WidthZ() + fireRadius;
    if (std::fabs(pos.z - firePos.z) > reach)
        return 0;
    if (std::fabs(pos.x - firePos.x) > reach)
        return 0;
    if (!model->CheckCollision_Sphere(firePos, fireRadius))
        return 0;

    _Damage();
    return 1;
}

void XBossBase::_Damage() {
    if (!damagable)
        return;

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(0x0270, pos.z, lookAt.z);
    damageCounter = 12;
    model->UseWhiteMaterial(1);

    --healthSub;
    if (healthSub > 0)
        return;

    --healthMain;
    if (healthMain > 0) {
        healthSub = healthSubMax;
        return;
    }

    game->app->GetMidiList()->Stop();
    explodeCenterPos = pos;
    localCounter = 0;
    liveState = DEAD;
}

void XBossBase::_CheckBattleStarted() {
    if (!battleStarted)
        battleStarted = 1;
}

void XBossBase::_SetPos(const D3DVECTOR& _pos) {
    pos = _pos;
    collideBox->SetPos(_pos);
}

void XBossBase::_UpdateWorldMatrix() {
    const D3DVECTOR objectScale = MakeD3DVector(scale, scale, scale);
    model->SetScale(objectScale);
    model->SetRoll(roll);
    model->SetPitch(pitch);
    model->SetYaw(yaw);
    model->SetPos(pos);
    model->UpdateWorldMatrix();
}

void XBossBase::_ProcessDamage() {
    if (damageCounter <= 0)
        return;

    --damageCounter;
    if (damageCounter <= 0)
        model->UseWhiteMaterial(0);
}

int XBossBase::_CollisionCheck_Hero(XHeroBase& hero) {
    if (scale <= 0.0f || liveState != NORMAL ||
        hero.GetLiveState() != XHeroBase::NORMAL)
        return 0;

    const D3DVECTOR& heroPos = hero.GetPos();
    const XCollideBox& heroBox = hero.GetCollideBox();
    if (std::fabs(pos.z - heroPos.z) >
        collideBox->WidthHalfZ() + heroBox.WidthHalfZ())
        return 0;
    if (std::fabs(pos.x - heroPos.x) >
        collideBox->WidthHalfX() + heroBox.WidthHalfX())
        return 0;
    if (!model->CheckCollision(hero.GetModel()))
        return 0;

    hero.Damage();
    hero.KnockBack(pos);
    return 1;
}

XBoss_Genie::XBoss_Genie(XGameObject* _game, const D3DVECTOR& _pos)
    : XBossBase(_game, _pos), moveState(NON), moveDest(CENTER),
      attackState(ATTACK_NON), refPosY(0.0f), destYaw(0.0f),
      destPos(MakeD3DVector(0.0f, 0.0f, 0.0f)), offsetCounter(0), attackCounter(0),
      idleFrames(0), fireCount(0), genieLamp(nullptr) {
    model = new JObject3DX(game->app->GetModelList(), 0x01ee);
    model->AppendFrame(0x01ec);
    model->AppendFrame(0x01ed);
    model->SetCollisionModel(0x01eb);
    shadow = new XShadowSimple(game, 140.0f);
    collideBox = new XCollideBox(game->app, 200.0f, 200.0f);
    scale = 0.0f;
    _UpdateWorldMatrix();

    genieLamp = game->staticObjList->CreateGenieLamp(startPos);
    explodeRadius = 80.0f;
    healthSubMax = 15;
    healthSub = healthSubMax;
    liveState = NORMAL;
    moveState = HIDE;
    if (game->app->GetLevelStatus().currentWorld == 3) {
        healthSubMax = 20;
    }
}

XBoss_Genie::~XBoss_Genie() = default;

void XBoss_Genie::Render() {
    if (moveState != HIDE)
        XBossBase::Render();
}

void XBoss_Genie::ProcessFrame() {
    XBossBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case HIDE:        _ProcessFrame_Hide(); break;
    case STEAM:       _ProcessFrame_Steam(); break;
    case APPEAR:      _ProcessFrame_Appear(); break;
    case IDLE:        _ProcessFrame_Idle(); break;
    case MOVE:        _ProcessFrame_Move(); break;
    case OPENMOUTH:   _ProcessFrame_OpenMouth(); break;
    case CLOSEMOUTH:  _ProcessFrame_CloseMouth(); break;
    case ATTACK:      _ProcessFrame_Attack(); break;
    default:          break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XBoss_Genie::_Damage() {
    XBossBase::_Damage();
    if (moveState == IDLE)
        idleFrames -= 50;
}

D3DVECTOR XBoss_Genie::_GetMouthPos() {
    return MakeD3DVector(pos.x + std::sin(yaw) * 34.0f,
                     pos.y + 62.0f,
                     pos.z + std::cos(yaw) * 34.0f);
}

void XBoss_Genie::_UpdatePosY() {
    ++offsetCounter;
    const float phase =
        (static_cast<float>(offsetCounter % 200u) / 200.0f) * kTwoPi;
    pos.y = refPosY + std::sin(phase + kPi) * 8.0f;
}

void XBoss_Genie::_ProcessFrame_Hide() {
    if (game->FindDistanceToCloserHeroXZ(pos) < 80.0f) {
        localCounter = 0;
        moveState = STEAM;
    }
}

void XBoss_Genie::_ProcessFrame_Steam() {
    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a3, pos.z, lookAt.z);
        genieLamp->StartShaking();
    }

    if (genieLamp->GetMoveState() == XStaticObj_GenieLamp::NORMAL) {
        localCounter = 0;
        moveState = APPEAR;
    }
}

void XBoss_Genie::_ProcessFrame_Appear() {
    const D3DVECTOR& holePos = genieLamp->GetHolePos();
    const float holeHeightOffset = holePos.y - startPos.y;

    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a1, pos.z, lookAt.z);
        yaw = 0.6545026302f;
        scale = 0.0f;
        _SetPos(holePos);
    }

    const float t = static_cast<float>(localCounter) / 500.0f;
    scale = std::sin(t * kHalfPi);
    pos.y = holeHeightOffset + (80.0f - holeHeightOffset) * t +
            std::sin(t * kPi) * 120.0f + startPos.y;
    yaw = NormaliseAngle(
        yaw + kDegreesToRadians * (1.0f - t) * 15.0f);

    if (localCounter >= 500) {
        refPosY = pos.y;
        localCounter = 0;
        moveState = IDLE;
    }
}

void XBoss_Genie::_ProcessFrame_Idle() {
    if (localCounter == 1)
        idleFrames = static_cast<int>(RandomI(4, 8, 1) * 100);

    _UpdatePosY();
    const float heroDirection = game->FindDirToCloserHero(pos);
    yaw = MakeAngleCloseTo(yaw, heroDirection, 0.05f, 0.0f,
                           0.0139626339f);
    if (localCounter >= static_cast<unsigned int>(idleFrames)) {
        localCounter = 0;
        moveState = OPENMOUTH;
    }
}

void XBoss_Genie::_ProcessFrame_Move() {
    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a4, pos.z, lookAt.z);
        moveDest = static_cast<MOVEDEST>(
            (static_cast<int>(moveDest) + static_cast<int>(Random(2)) + 1) % 3);
        destPos = startPos;
        if (moveDest == LEFT)
            destPos.z -= 380.0f;
        else if (moveDest == RIGHT)
            destPos.z += 380.0f;
        destYaw = FindDirectionXZ(pos, destPos);
    }

    _UpdatePosY();
    pos.z = MakeValueCloseTo(pos.z, destPos.z, 0.05f, 0.1f, 2.5f);
    yaw = MakeAngleCloseTo(yaw, destYaw, 0.1f, 0.0f, FLT_MAX);
    if (pos.z == destPos.z) {
        localCounter = 0;
        moveState = IDLE;
    }
}

void XBoss_Genie::_ProcessFrame_OpenMouth() {
    if (localCounter == 10)
        frame = 1;
    if (localCounter == 40)
        frame = 2;

    _UpdatePosY();
    const float heroDirection = game->FindDirToCloserHero(pos);
    yaw = MakeAngleCloseTo(yaw, heroDirection, 0.05f, 0.0f, 0.05f);
    if (localCounter >= 60) {
        localCounter = 0;
        moveState = ATTACK;
    }
}

void XBoss_Genie::_ProcessFrame_CloseMouth() {
    if (localCounter == 10)
        frame = 1;
    if (localCounter == 40)
        frame = 0;

    _UpdatePosY();
    const float heroDirection = game->FindDirToCloserHero(pos);
    yaw = MakeAngleCloseTo(yaw, heroDirection, 0.05f, 0.0f, 0.05f);
    if (localCounter >= 100) {
        localCounter = 0;
        moveState = MOVE;
    }
}

void XBoss_Genie::_ProcessFrame_Attack() {
    if (localCounter == 1) {
        fireCount = 0;
        attackCounter = 0;
        attackState = ATTACK_ROTATE;
    }
    ++attackCounter;
    _UpdatePosY();

    if (attackState == ATTACK_ROTATE) {
        const float heroDirection = game->FindDirToCloserHero(pos);
        yaw = MakeAngleCloseTo(yaw, heroDirection, 0.05f, 0.0f, FLT_MAX);
        if (attackCounter >= 30) {
            attackCounter = 0;
            attackState = ATTACK_FIRE;
        }
    } else if (attackState == ATTACK_FIRE) {
        if (attackCounter == 5) {
            const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x02a2, pos.z, lookAt.z);
            game->bulletList->CreateNeedleBall(_GetMouthPos(), yaw);
            ++fireCount;
        }
        if (attackCounter >= 20) {
            attackCounter = 0;
            attackState = ATTACK_ROTATE;
        }
    }

    if (fireCount >= 30) {
        localCounter = 0;
        moveState = CLOSEMOUTH;
    } else if (game->FindDistanceToCloserHeroXZ(pos) < 80.0f) {
        localCounter = 0;
        moveState = CLOSEMOUTH;
    }
}
