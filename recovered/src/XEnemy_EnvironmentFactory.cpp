#include "recovered_enemy.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_map_object.hpp"
#include "recovered_object3d.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr float kPiOver2 = 1.57079637f;
constexpr float kTwoPi = 6.28318548f;
constexpr float kStalactiteAlertRange = 60.0f;

JObject3DX* MakeEnemyModel(XGameObject* game, WORD modelId) {
    return new (std::nothrow) JObject3DX(game->app->GetModelList(), modelId);
}

void SetCollisionModel(JObject3DX* model, WORD collisionModelId) {
    if (model != nullptr)
        model->SetCollisionModel(collisionModelId);
}

XCollideBox* MakeEnemyBox(XGameObject* game, float width, float height,
                          const D3DVECTOR& position) {
    XCollideBox* box =
        new (std::nothrow) XCollideBox(game->app, width, height);
    if (box != nullptr)
        box->SetPos(position);
    return box;
}

XCollideBox* MakeEnemyBox(XGameObject* game, const D3DVECTOR& size,
                          const D3DVECTOR& position) {
    XCollideBox* box = new (std::nothrow) XCollideBox(game->app, size);
    if (box != nullptr)
        box->SetPos(position);
    return box;
}

void PlayEnemySound(XGameObject* game, WORD soundId, float soundPosZ) {
    const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
    game->app->PlaySoundA(soundId, soundPosZ, cameraPos.z);
}
} // namespace

XEnemyBase* XEnemyList::CreateEnemy(const D3DVECTOR& _pos,
                                    unsigned char type) {
    const int index = GetNullIndex();
    if (index < 0)
        return nullptr;

    XEnemyBase* created = nullptr;
    const int currentOID = lastOID;

    switch (type) {
    case 0x61:
        created = new (std::nothrow) XEnemy_Slime(
            game, currentOID, _pos, XEnemyBase::SMALL);
        break;
    case 0x62:
        created = new (std::nothrow) XEnemy_Bee(
            game, currentOID, _pos, XEnemyBase::SMALL);
        break;
    case 0x63:
        created = new (std::nothrow) XEnemy_Squid(
            game, currentOID, _pos, XEnemyBase::SMALL);
        break;
    case 0x64:
        created = new (std::nothrow) XEnemy_Wallaby(
            game, currentOID, _pos, XEnemyBase::SMALL);
        break;
    case 0x65:
        created = new (std::nothrow) XEnemy_Turtle(game, currentOID, _pos);
        break;
    case 0x66:
        created = new (std::nothrow) XEnemy_Kiwi(game, currentOID, _pos);
        break;
    case 0x67:
        created = new (std::nothrow) XEnemy_Ghost(game, currentOID, _pos);
        break;
    case 0x68:
        created = new (std::nothrow) XEnemy_Mushroom(
            game, currentOID, _pos, XEnemyBase::SMALL);
        break;
    case 0x69: {
        const int fishType =
            game->app->GetLevelStatus().currentWorld < 2 ? 1 : 0;
        created = new (std::nothrow) XEnemy_Fish(
            game, currentOID, _pos, fishType);
        break;
    }
    case 0x6a:
        created = new (std::nothrow) XEnemy_Barrel(game, currentOID, _pos);
        break;
    case 0x6b:
        created = new (std::nothrow) XEnemy_Hammer(game, currentOID, _pos);
        break;
    case 0x6d:
        created = new (std::nothrow) XEnemy_NeedleFan(
            game, currentOID, _pos);
        break;
    case 0x6f:
        created = new (std::nothrow) XEnemy_Needle(
            game, currentOID, _pos, 0);
        break;
    case 0x70:
        created = new (std::nothrow) XEnemy_Needle(
            game, currentOID, _pos, 1);
        break;
    case 0x71:
        created = new (std::nothrow) XEnemy_Fan(
            game, currentOID, _pos, 4);
        break;
    case 0x72:
        created = new (std::nothrow) XEnemy_Fan(
            game, currentOID, _pos, 0);
        break;
    case 0x73:
        created = new (std::nothrow) XEnemy_Fan(
            game, currentOID, _pos, 2);
        break;
    case 0x74:
        created = new (std::nothrow) XEnemy_FloorFan(
            game, currentOID, _pos);
        break;
    case 0x75:
        created = new (std::nothrow) XEnemy_Stalactite(
            game, currentOID, _pos);
        break;
    case 0x76:
        created = new (std::nothrow) XEnemy_FenceDoor(
            game, currentOID, _pos, XEnemy_FenceDoor::X_AXIS);
        break;
    case 0x77:
        created = new (std::nothrow) XEnemy_FenceDoor(
            game, currentOID, _pos, XEnemy_FenceDoor::Z_AXIS);
        break;
    case 0x78:
        created = new (std::nothrow) XEnemy_NeedleBall(
            game, currentOID, _pos, XEnemy_NeedleBall::X_AXIS);
        break;
    case 0x79:
        created = new (std::nothrow) XEnemy_NeedleBall(
            game, currentOID, _pos, XEnemy_NeedleBall::Z_AXIS);
        break;
    case 0x7a:
        created = new (std::nothrow) XEnemy_JumpNeedle(
            game, currentOID, _pos);
        break;
    case 0x30:
        created = new (std::nothrow) XEnemy_Wallaby(
            game, currentOID, _pos, XEnemyBase::KING);
        break;
    case 0x31:
        created = new (std::nothrow) XEnemy_Slime(
            game, currentOID, _pos, XEnemyBase::KING);
        break;
    case 0x32:
        created = new (std::nothrow) XEnemy_Mushroom(
            game, currentOID, _pos, XEnemyBase::KING);
        break;
    case 0x33:
        created = new (std::nothrow) XEnemy_Bee(
            game, currentOID, _pos, XEnemyBase::KING);
        break;
    case 0x34:
        created = new (std::nothrow) XEnemy_Squid(
            game, currentOID, _pos, XEnemyBase::KING);
        break;
    case 0x35:
        created = new (std::nothrow) XEnemy_Slime(
            game, currentOID, _pos, XEnemyBase::QUEEN);
        break;
    default:
        break;
    }

    enemyArray[index] = created;
    ++lastOID;
    return enemyArray[index];
}

XEnemy_Stalactite::XEnemy_Stalactite(XGameObject* _game, int _OID,
                                     const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON),
      verticalSpeed(0.0f) {
    model = MakeEnemyModel(game, 0x01cf);
    SetCollisionModel(model, 0x01d0);
    shadow = new (std::nothrow) XShadowSimple(game, 40.0f);
    collideBox = MakeEnemyBox(game, 40.0f, 120.0f, startPos);

    yaw = UnitRand() * kTwoPi;
    _SetPosY(220.0f);
    _UpdateWorldMatrix();
    damagable = 0;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Stalactite::~XEnemy_Stalactite() = default;

void XEnemy_Stalactite::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WAIT: _ProcessFrame_Wait(); break;
    case DROP: _ProcessFrame_Drop(); break;
    case STAY: _ProcessFrame_Stay(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Stalactite::_ProcessFrame_Wait() {
    XHeroBase* hero = game->GetCloserHero(startPos);
    if (hero == nullptr)
        return;

    const D3DVECTOR& heroPos = hero->GetPos();
    if (std::fabs(pos.z - heroPos.z) > kStalactiteAlertRange ||
        std::fabs(pos.x - heroPos.x) > kStalactiteAlertRange ||
        ApproxDistanceXZ(startPos, heroPos) > kStalactiteAlertRange)
        return;

    localCounter = 0;
    moveState = DROP;
}

void XEnemy_Stalactite::_ProcessFrame_Drop() {
    if (localCounter == 1)
        verticalSpeed = 0.0f;

    yaw = NormaliseAngle(yaw + 0.0698131695f);
    if (localCounter <= 80)
        return;

    verticalSpeed -= 0.08f;
    if (verticalSpeed < -4.0f)
        verticalSpeed = -4.0f;
    _SetPosY(pos.y + verticalSpeed);

    if (localCounter == 100)
        PlayEnemySound(game, 0x0277, pos.z);

    if (startPos.y - 45.0f <= pos.y)
        return;

    PlayEnemySound(game, 0x0276, pos.z);
    game->camera->StartShaking(2.0f);

    D3DVECTOR landPos = pos;
    landPos.y += 0.5f;
    game->particleList->CreateLandEffect(landPos);
    localCounter = 0;
    moveState = STAY;
}

void XEnemy_Stalactite::_ProcessFrame_Stay() {}

XEnemy_FenceDoor::XEnemy_FenceDoor(XGameObject* _game, int _OID,
                                   const D3DVECTOR& _pos, TYPE _type)
    : XEnemyBase(_game, _OID, _pos, SMALL), type(_type),
      collideBoxForHero(nullptr) {
    model = MakeEnemyModel(game, 0x01dc);
    SetCollisionModel(model, 0x01dd);

    D3DVECTOR boxSize;
    if (type == X_AXIS) {
        boxSize = MakeD3DVector(40.0f, 82.0f, 10.0f);
    } else {
        yaw = -kPiOver2;
        boxSize = MakeD3DVector(10.0f, 82.0f, 40.0f);
    }
    collideBox = MakeEnemyBox(game, boxSize, startPos);

    if (game->staticObjList != nullptr) {
        collideBoxForHero = game->staticObjList->CreateCollideBox(
            startPos, boxSize);
        if (collideBoxForHero != nullptr)
            collideBoxForHero->SetBlockFire(0);
    }

    _UpdateWorldMatrix();
    health = 5;
    damageCounter = 0;
    liveState = NORMAL;
}

XEnemy_FenceDoor::~XEnemy_FenceDoor() = default;

void XEnemy_FenceDoor::ProcessFrame() {
    if (liveState == NON)
        return;

    ++localCounter;
    if (damageCounter > 0) {
        --damageCounter;
        if (damageCounter <= 0 && model != nullptr)
            model->UseWhiteMaterial(0);
    }
    if (liveState != DEAD)
        return;

    pos.y += collideBox->Height() * 0.5f;
    game->particleList->CreateEnemyExplode(pos, 0);
    if (collideBoxForHero != nullptr)
        collideBoxForHero->SetEnabled(0);
    PlayEnemySound(game, 0x0267, pos.z);
    liveState = NON;
}

XEnemy_Barrel::XEnemy_Barrel(XGameObject* _game, int _OID,
                             const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), collideBoxForHero(nullptr) {
    model = MakeEnemyModel(game, 0x01f6);
    SetCollisionModel(model, 0x0204);
    shadow = new (std::nothrow) XShadowSimple(game, 37.0f);
    collideBox = MakeEnemyBox(game, 27.0f, 42.8f, startPos);

    if (game->staticObjList != nullptr) {
        collideBoxForHero = game->staticObjList->CreateCollideBox(
            startPos, 27.0f, 42.8f);
        if (collideBoxForHero != nullptr)
            collideBoxForHero->SetBlockFire(0);
    }

    sizeType = KING;
    health = 10;
    chasable = 0;
    damageCounter = 0;
    liveState = NORMAL;
    _UpdateWorldMatrix();
}

XEnemy_Barrel::~XEnemy_Barrel() = default;

void XEnemy_Barrel::ProcessFrame() {
    if (liveState == NON)
        return;

    ++localCounter;
    if (damageCounter > 0) {
        --damageCounter;
        if (damageCounter <= 0 && model != nullptr)
            model->UseWhiteMaterial(0);
    }
    if (liveState != DEAD)
        return;

    pos.y += collideBox->Height() * 0.5f;
    game->particleList->CreateEnemyExplode(pos, 0);
    if (collideBoxForHero != nullptr)
        collideBoxForHero->SetEnabled(0);

    ++game->barrelCount;
    if (game->barrelCount % 3 == 0)
        game->coinList->CreateHeart(*this);
    else
        game->coinList->CreateEnemyCoin(*this);

    PlayEnemySound(game, 0x0267, pos.z);
    liveState = NON;
}

XEnemy_NeedleBall::XEnemy_NeedleBall(XGameObject* _game, int _OID,
                                     const D3DVECTOR& _pos, TYPE _type)
    : XEnemyBase(_game, _OID, _pos, SMALL), type(_type), moveSpeed(0.75f),
      rotSpeed(0.0453785583f) {
    model = MakeEnemyModel(game, 0x01f1);
    SetCollisionModel(model, 0x01f5);
    shadow = new (std::nothrow) XShadowSimple(game, 38.0f);
    collideBox = MakeEnemyBox(game, 40.0f, 40.0f, startPos);

    yaw = type == X_AXIS ? kPiOver2 : 0.0f;
    _SetPosY(startPos.y + 20.0f);
    _UpdateWorldMatrix();
    damagable = 0;
    liveState = NORMAL;
}

XEnemy_NeedleBall::~XEnemy_NeedleBall() = default;

void XEnemy_NeedleBall::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    // In the original, yaw selects the travel axis; pitch turns the ball.
    pitch = NormaliseAngle(pitch + rotSpeed);
    if (type == X_AXIS) {
        float desiredX = pos.x + moveSpeed;
        if (_UpdatePosX(desiredX)) {
            moveSpeed *= -1.0f;
            rotSpeed *= -1.0f;
        }
    } else {
        float desiredZ = pos.z + moveSpeed;
        if (_UpdatePosZ(desiredZ)) {
            moveSpeed *= -1.0f;
            rotSpeed *= -1.0f;
        }
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

float RandomAngleInRange(float currentAngle, float range) {
    const float delta = (UnitRand() - 0.5f) * range;
    return NormaliseAngle(currentAngle + delta);
}
