#include "recovered_enemy.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_map_object.hpp"
#include "recovered_object3d.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr float kPiOver2 = 1.57079637f;
constexpr float kTwoPi = 6.28318548f;
constexpr float kDegreesToRadians = 0.0174532924f;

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

float SideFanDistanceFactor(float distance) {
    if (distance < 30.0f)
        return 1.0f;
    if (distance < 56.0f)
        return 1.0f - (distance - 30.0f) / 26.0f;
    return 0.0f;
}

float WindDistanceFactor(float distance) {
    const float limited = GetMinF(320.0f, std::fabs(distance));
    return std::cos((limited / 320.0f) * kPiOver2);
}

float FloorFanDistanceFactor(float distance) {
    if (distance < 30.0f)
        return 1.0f;
    if (distance < 58.0f)
        return 1.0f - (distance - 30.0f) / 28.0f;
    return 0.0f;
}
} // namespace

XEnemy_Needle::XEnemy_Needle(XGameObject* _game, int _OID,
                             const D3DVECTOR& _pos, int _movable)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON),
      movable(_movable) {
    model = MakeEnemyModel(game, 0x018a);
    SetCollisionModel(model, 0x01c8);
    collideBox = MakeEnemyBox(game, 34.0f, 70.0f, startPos);

    startPos.y -= 40.5f;
    _SetPosY(startPos.y);
    _UpdateWorldMatrix();
    noCollisionWhenHeroDamaged = 1;
    damagable = 0;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Needle::~XEnemy_Needle() = default;

void XEnemy_Needle::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WAIT: _ProcessFrame_Wait(); break;
    case WAIT2: _ProcessFrame_Wait2(); break;
    case MOVEUP: _ProcessFrame_MoveUp(); break;
    case MOVEDOWN: _ProcessFrame_MoveDown(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Needle::_ProcessFrame_Wait() {
    if (movable == 0)
        return;

    const int world = game->app->GetLevelStatus().currentWorld;
    const unsigned int waitFrames = 200 - world * 20;
    if (localCounter < waitFrames)
        return;

    localCounter = 0;
    moveState = MOVEDOWN;
}

void XEnemy_Needle::_ProcessFrame_Wait2() {
    const int world = game->app->GetLevelStatus().currentWorld;
    const unsigned int waitFrames = 200 - world * 20;
    if (localCounter < waitFrames)
        return;

    localCounter = 0;
    moveState = MOVEUP;
}

void XEnemy_Needle::_ProcessFrame_MoveUp() {
    const float phase = static_cast<float>(localCounter) / 50.0f;
    const float offset = std::sin(phase * kPiOver2) * 30.0f - 30.0f;
    const float desiredY = startPos.y + offset;
    _SetPosY(desiredY);

    if (localCounter < 50)
        return;
    localCounter = 0;
    moveState = WAIT;
}

void XEnemy_Needle::_ProcessFrame_MoveDown() {
    const float phase = static_cast<float>(localCounter) / 50.0f;
    const float offset = std::sin(phase * kPiOver2) * 30.0f;
    const float desiredY = startPos.y - offset;
    _SetPosY(desiredY);

    if (localCounter < 50)
        return;
    localCounter = 0;
    moveState = WAIT2;
}

XEnemy_JumpNeedle::XEnemy_JumpNeedle(XGameObject* _game, int _OID,
                                     const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON), checkPos(_pos) {
    model = MakeEnemyModel(game, 0x0293);
    SetCollisionModel(model, 0x01c8);
    collideBox = MakeEnemyBox(game, 34.0f, 70.0f, startPos);

    _SetPosY(pos.y - 40.0f);
    _UpdateWorldMatrix();
    noCollisionWhenHeroDamaged = 1;
    damagable = 0;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_JumpNeedle::~XEnemy_JumpNeedle() = default;

void XEnemy_JumpNeedle::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WAIT: _ProcessFrame_Wait(); break;
    case WAIT2: _ProcessFrame_Wait2(); break;
    case MOVEUP: _ProcessFrame_MoveUp(); break;
    case MOVEDOWN: _ProcessFrame_MoveDown(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_JumpNeedle::_ProcessFrame_Wait() {
    if (localCounter <= 150)
        return;

    XHeroBase* hero = game->GetCloserHero(checkPos);
    if (std::fabs(hero->GetPos().z - checkPos.z) >= 64.0f)
        return;
    if (hero->GetLiveState() != XHeroBase::NORMAL)
        return;

    localCounter = 0;
    moveState = MOVEUP;
}

void XEnemy_JumpNeedle::_ProcessFrame_Wait2() {
    if (localCounter < 200)
        return;
    localCounter = 0;
    moveState = MOVEDOWN;
}

void XEnemy_JumpNeedle::_ProcessFrame_MoveUp() {
    const float phase = static_cast<float>(localCounter) / 30.0f;
    const float offset = std::sin(phase * kPiOver2) * 40.0f - 40.0f;
    const float desiredY = startPos.y + offset;
    _SetPosY(desiredY);

    if (localCounter == 10) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02ae, pos.z, lookAt.z);
    }
    if (localCounter < 30)
        return;
    localCounter = 0;
    moveState = WAIT2;
}

void XEnemy_JumpNeedle::_ProcessFrame_MoveDown() {
    const float phase = static_cast<float>(localCounter) / 150.0f;
    const float desiredY = startPos.y - phase * 40.0f;
    _SetPosY(desiredY);

    if (localCounter < 150)
        return;
    localCounter = 0;
    moveState = WAIT;
}

XEnemy_Fan::XEnemy_Fan(XGameObject* _game, int _OID,
                       const D3DVECTOR& _pos, int _dir)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON),
      fanBase(nullptr), dir(_dir) {
    model = MakeEnemyModel(game, 0x01ca);
    SetCollisionModel(model, 0x01c9);
    shadow = new (std::nothrow) XShadowSimple(game, 32.0f);
    collideBox = MakeEnemyBox(game, 70.0f, 85.0f, startPos);

    yaw = static_cast<float>(dir) * 0.785398185f;
    pos.x += std::sin(yaw) * 10.8f;
    pos.z += std::cos(yaw) * 10.8f;
    pos.y += 44.5f;
    _UpdateWorldMatrix();

    fanBase = MakeEnemyModel(game, 0x01cb);
    if (fanBase != nullptr) {
        fanBase->SetPos(startPos);
        fanBase->SetYaw(yaw);
        fanBase->UpdateWorldMatrix();
    }
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(startPos, 20.0f, 52.0f);

    noCollisionWhenHeroDamaged = 1;
    damagable = 0;
    liveState = NORMAL;
    moveState = ROTATE;
}

XEnemy_Fan::~XEnemy_Fan() {
    delete fanBase;
    fanBase = nullptr;
}

void XEnemy_Fan::Render() {
    if (liveState == NON || !game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (fanBase != nullptr)
        fanBase->Render();
    if (shadow != nullptr) {
        shadow->SetPosXZ(pos);
        shadow->Render();
    }
}

void XEnemy_Fan::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    if (moveState == ROTATE)
        _ProcessFrame_Rotate();
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Fan::_ProcessFrame_Rotate() {
    // The original rotates the rotor around its local roll axis; yaw stays
    // fixed at the direction of the fan housing and its wind.
    roll = NormaliseAngle(roll - 0.157079637f);
    _PushHero(game->heroA);
    _PushHero(game->heroB);
}

void XEnemy_Fan::_PushHero(XHeroBase* hero) {
    if (liveState != NORMAL || hero->GetLiveState() != XHeroBase::NORMAL)
        return;

    const D3DVECTOR center = hero->GetCenterPos();
    float push = 0.0f;
    if (dir == 2) {
        if (std::fabs(pos.z - center.z) > 58.0f ||
            std::fabs(pos.y - center.y) > 58.0f ||
            center.x < pos.x || center.x > pos.x + 320.0f)
            return;

        const float planeDistance = ExactDistanceZY(center, pos);
        const float distanceFactor = SideFanDistanceFactor(planeDistance);
        const float force = WindDistanceFactor(center.x - pos.x) *
                            distanceFactor;
        hero->IncreasePushX(force);
        return;
    }

    if (dir == 0) {
        if (std::fabs(pos.x - center.x) > 58.0f ||
            std::fabs(pos.y - center.y) > 58.0f ||
            center.z < pos.z || center.z > pos.z + 320.0f)
            return;

        const float planeDistance = ExactDistanceXY(center, pos);
        const float distanceFactor = SideFanDistanceFactor(planeDistance);
        const float force = 1.2f * WindDistanceFactor(center.z - pos.z) *
                            distanceFactor;
        hero->IncreasePushZ(force);
        return;
    }

    if (dir == 4) {
        if (std::fabs(pos.x - center.x) > 56.0f ||
            std::fabs(pos.y - center.y) > 56.0f ||
            center.z < pos.z - 320.0f || center.z > pos.z)
            return;

        const float planeDistance = ExactDistanceXY(center, pos);
        const float distanceFactor = SideFanDistanceFactor(planeDistance);
        const float force = -1.2f * WindDistanceFactor(center.z - pos.z) *
                            distanceFactor;
        hero->IncreasePushZ(force);
    }
}

XEnemy_FloorFan::XEnemy_FloorFan(XGameObject* _game, int _OID,
                                 const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON),
      fanBase(nullptr) {
    model = MakeEnemyModel(game, 0x01cd);
    SetCollisionModel(model, 0x01cc);
    _UpdateWorldMatrix();
    shadow = new (std::nothrow) XShadowSimple(game, 28.0f);
    collideBox = MakeEnemyBox(game, 80.0f, 20.0f, startPos);

    fanBase = MakeEnemyModel(game, 0x01ce);
    if (fanBase != nullptr) {
        fanBase->SetPos(startPos);
        fanBase->UpdateWorldMatrix();
    }
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(startPos, 20.0f, 20.0f);

    noCollisionWhenHeroDamaged = 1;
    damagable = 0;
    liveState = NORMAL;
    moveState = ROTATE;
}

XEnemy_FloorFan::~XEnemy_FloorFan() {
    delete fanBase;
    fanBase = nullptr;
}

void XEnemy_FloorFan::Render() {
    if (liveState == NON || !game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (fanBase != nullptr)
        fanBase->Render();
    if (shadow != nullptr) {
        shadow->SetPosXZ(pos);
        shadow->Render();
    }
}

void XEnemy_FloorFan::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    if (moveState == ROTATE)
        _ProcessFrame_Rotate();
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_FloorFan::_ProcessFrame_Rotate() {
    yaw = NormaliseAngle(yaw - 0.17453292f);
    _PushHero(game->heroA);
    _PushHero(game->heroB);
}

void XEnemy_FloorFan::_PushHero(XHeroBase* hero) {
    if (liveState != NORMAL || hero->GetLiveState() != XHeroBase::NORMAL)
        return;

    const D3DVECTOR& heroPos = hero->GetPos();
    if (std::fabs(pos.z - heroPos.z) > 58.0f ||
        std::fabs(pos.x - heroPos.x) > 58.0f ||
        pos.y + 10.0f > heroPos.y)
        return;

    const float verticalDistance = GetMinF(320.0f,
                                           std::fabs(pos.y - heroPos.y));
    const float verticalFactor =
        std::cos((verticalDistance / 320.0f) * kPiOver2);
    const float horizontalFactor =
        FloorFanDistanceFactor(ExactDistanceXZ(heroPos, pos));
    const float wavePhase = static_cast<float>(localCounter % 120) / 120.0f;
    const float waveStrength = 4.8f + 0.8f * std::sin(wavePhase * kTwoPi);
    const float force = waveStrength * verticalFactor * horizontalFactor;

    if (force <= 0.0f)
        return;
    hero->IncreasePushY(force);
    hero->beingPushedByFloorFan = 1;
}
