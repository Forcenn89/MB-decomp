#include "recovered_enemy.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_map_object.hpp"
#include "recovered_object3d.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cfloat>
#include <cmath>
#include <new>

namespace {
constexpr float kPi = 3.14159274f;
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

void PlayHammerSound(XGameObject* game, float soundPosZ, WORD soundId) {
    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(soundId, soundPosZ, lookAt.z);
}

void CreateHammerImpact(XGameObject* game, const D3DVECTOR& position,
                        float yaw, bool behind) {
    D3DVECTOR effectPos = position;
    const float direction = behind ? -1.0f : 1.0f;
    effectPos.x += std::sin(yaw) * 60.0f * direction;
    effectPos.y += 0.5f;
    effectPos.z += std::cos(yaw) * 60.0f * direction;
    game->particleList->CreateHammerEffect(effectPos);
}

} // namespace

XEnemy_Fish::XEnemy_Fish(XGameObject* _game, int _OID,
                         const D3DVECTOR& _pos, int _typeA)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON), typeA(_typeA),
      posAngle(0.0f), jumpTravel(0.0f), walkCounter(0), jumpReadyTimer(0),
      jumpStart{0.0f, 0.0f, 0.0f}, jumpEnd{0.0f, 0.0f, 0.0f},
      clockwise(1) {
    startPos.x = 100.0f;
    startPos.y = -62.0f;

    model = MakeEnemyModel(game, typeA != 0 ? 0x0203 : 0x02af);
    if (model != nullptr) {
        if (typeA != 0) {
            const WORD frames[] = {0x0200, 0x0203, 0x0201, 0x0202};
            for (WORD frameId : frames)
                model->AppendFrame(frameId);
        } else {
            const WORD frames[] = {0x02b0, 0x02af, 0x02b1, 0x02b2};
            for (WORD frameId : frames)
                model->AppendFrame(frameId);
        }
    }
    SetCollisionModel(model, 0x01ff);
    collideBox = MakeEnemyBox(game, 200.0f, 120.0f, startPos);

    const D3DVECTOR initialPos = GetPosAtAngle(0.0f);
    pos = initialPos;
    _UpdateWorldMatrix();

    clockwise = Random(2) == 0 ? 1 : 0;
    jumpReadyTimer = typeA != 0 ? static_cast<int>(RandomI(2, 5, 1))
                                : static_cast<int>(RandomI(1, 2, 1));
    damagable = 0;
    chasable = 0;
    collidable = 0;
    liveState = NORMAL;
    moveState = SWIM1;
}

XEnemy_Fish::~XEnemy_Fish() = default;

void XEnemy_Fish::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case SWIM1: _ProcessFrame_Swim1(); break;
    case SWIM2: _ProcessFrame_Swim2(); break;
    case JUMP1:
    case JUMP2: _ProcessFrame_Jump(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

D3DVECTOR XEnemy_Fish::GetPosAtAngle(float angle) const {
    const float radialAngle = angle - 1.57079637f;
    return MakeD3DVector(startPos.x + std::sin(radialAngle) * 80.0f,
                     startPos.y,
                     startPos.z + std::cos(radialAngle) * 80.0f);
}

void XEnemy_Fish::_ProcessFrame_Swim1() {
    if (localCounter == 1)
        posAngle = 0.0f;

    if (clockwise != 0) {
        posAngle += kDegreesToRadians;
        if (posAngle >= kPi)
            posAngle = kPi;
    } else {
        posAngle -= kDegreesToRadians;
        if (posAngle <= -kPi)
            posAngle = -kPi;
    }

    const D3DVECTOR oldPos = pos;
    pos = GetPosAtAngle(posAngle);
    const float direction = FindDirectionXZ(oldPos, pos);
    yaw = MakeAngleCloseTo(yaw, direction, 0.1f, 0.0f, FLT_MAX);
    pitch = MakeAngleCloseTo(pitch, 0.0f, 0.1f, 0.0f, FLT_MAX);

    ++walkCounter;
    frame = static_cast<int>((walkCounter / 12) % 4);

    if (posAngle < kPi && posAngle > -kPi)
        return;

    localCounter = 0;
    --jumpReadyTimer;
    moveState = jumpReadyTimer <= 0 ? JUMP2 : SWIM2;
}

void XEnemy_Fish::_ProcessFrame_Swim2() {
    if (localCounter == 1)
        posAngle = kPi;

    if (clockwise != 0) {
        posAngle += kDegreesToRadians;
        if (posAngle >= kTwoPi)
            posAngle = kTwoPi;
    } else {
        posAngle -= kDegreesToRadians;
        if (posAngle <= 0.0f)
            posAngle = 0.0f;
    }

    const D3DVECTOR oldPos = pos;
    pos = GetPosAtAngle(posAngle);
    const float direction = FindDirectionXZ(oldPos, pos);
    yaw = MakeAngleCloseTo(yaw, direction, 0.1f, 0.0f, FLT_MAX);
    pitch = MakeAngleCloseTo(pitch, 0.0f, 0.1f, 0.0f, FLT_MAX);

    ++walkCounter;
    frame = static_cast<int>((walkCounter / 12) % 4);

    if (posAngle < kTwoPi && posAngle > 0.0f)
        return;

    localCounter = 0;
    --jumpReadyTimer;
    moveState = jumpReadyTimer <= 0 ? JUMP1 : SWIM1;
}

void XEnemy_Fish::_ProcessFrame_Jump() {
    if (localCounter == 1) {
        jumpTravel = 0.0f;
        if (moveState == JUMP1) {
            jumpStart = MakeD3DVector(startPos.x - 80.0f, pos.y, startPos.z);
            jumpEnd = MakeD3DVector(startPos.x + 80.0f, pos.y, startPos.z);
        } else {
            jumpStart = MakeD3DVector(startPos.x + 80.0f, pos.y, startPos.z);
            jumpEnd = MakeD3DVector(startPos.x - 80.0f, pos.y, startPos.z);
        }
    }

    const D3DVECTOR oldPos = pos;
    jumpTravel += 0.008f;
    if (jumpTravel >= 1.0f)
        jumpTravel = 1.0f;
    pos = D3DVectorInterpolate(jumpStart, jumpEnd, jumpTravel);
    pos.y += std::sin(jumpTravel * kPi) * 92.0f;

    const float direction = FindDirectionXZ(oldPos, pos);
    yaw = MakeAngleCloseTo(yaw, direction, 0.1f, 0.0f, FLT_MAX);
    const float desiredPitch = -FindPitch(oldPos, pos);
    pitch = MakeAngleCloseTo(pitch, desiredPitch, 0.1f, 0.0f, FLT_MAX);

    if (jumpTravel > 0.3f && jumpTravel < 0.7f) {
        frame = 4;
    } else {
        ++walkCounter;
        frame = static_cast<int>((walkCounter / 12) % 4);
    }

    if (game->map->UseWater()) {
        const bool wasBelowWater = oldPos.y < -38.0f;
        const bool isBelowWater = pos.y < -38.0f;
        if (wasBelowWater != isBelowWater) {
            D3DVECTOR wavePos = pos;
            wavePos.y = -38.0f;
            game->particleList->CreateWaterWave(wavePos, 0, 1);
        }
    }

    if (jumpTravel < 1.0f)
        return;

    clockwise = Random(2) == 0 ? 1 : 0;
    jumpReadyTimer = typeA != 0 ? static_cast<int>(RandomI(2, 5, 1))
                                : static_cast<int>(RandomI(1, 2, 1));
    localCounter = 0;
    moveState = moveState == JUMP1 ? SWIM2 : SWIM1;
}

XEnemy_Hammer::XEnemy_Hammer(XGameObject* _game, int _OID,
                             const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON),
      hammerBase(nullptr) {
    model = MakeEnemyModel(game, 0x017b);
    SetCollisionModel(model, 0x017c);
    collideBox = MakeEnemyBox(game, 180.0f, 120.0f, startPos);

    hammerBase = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x017a);
    if (hammerBase != nullptr) {
        hammerBase->SetPos(startPos);
        hammerBase->UpdateWorldMatrix();
    }

    if (game->staticObjList != nullptr) {
        game->staticObjList->CreateCollideBox(startPos, 60.0f, 7.0f);
        game->staticObjList->CreateCollideBox(startPos, 35.0f, 35.0f);
    }

    yaw = kPi;
    _UpdateWorldMatrix();
    damagable = 0;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Hammer::~XEnemy_Hammer() {
    delete hammerBase;
    hammerBase = nullptr;
}

void XEnemy_Hammer::Render() {
    if (liveState == XEnemyBase::NON)
        return;
    if (model != nullptr)
        model->Render();
    if (hammerBase != nullptr)
        hammerBase->Render();
    if (collideBox != nullptr)
        collideBox->Render();
}

void XEnemy_Hammer::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WAIT: _ProcessFrame_Wait(); break;
    case MOVEUP: _ProcessFrame_MoveUp(); break;
    case MOVEDOWN: _ProcessFrame_MoveDown(); break;
    case ALERT: _ProcessFrame_Alert(); break;
    case ATTACK_START: _ProcessFrame_AttackStart(); break;
    case ATTACK_WAIT: _ProcessFrame_AttackWait(); break;
    case ATTACK_END: _ProcessFrame_AttackEnd(); break;
    case BEHIND_START: _ProcessFrame_BehindStart(); break;
    case BEHIND_WAIT: _ProcessFrame_BehindWait(); break;
    case BEHIND_END: _ProcessFrame_BehindEnd(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    if (hammerBase != nullptr) {
        hammerBase->SetYaw(yaw);
        hammerBase->UpdateWorldMatrix();
    }
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Hammer::_ProcessFrame_Wait() {
    if (game->FindDistanceToCloserHero(pos) >= 160.0f)
        return;
    localCounter = 0;
    moveState = MOVEUP;
}

void XEnemy_Hammer::_ProcessFrame_MoveUp() {
    pos.y += 0.5f;
    if (localCounter < 60)
        return;
    localCounter = 0;
    moveState = ALERT;
}

void XEnemy_Hammer::_ProcessFrame_MoveDown() {
    pos.y -= 0.5f;
    if (localCounter < 60)
        return;
    localCounter = 0;
    moveState = WAIT;
}

void XEnemy_Hammer::_ProcessFrame_Alert() {
    const float targetDirection = game->FindDirToCloserHero(pos);
    yaw = MakeAngleCloseTo_Constant(yaw, targetDirection, 0.0261799395f);
    const float distance = game->FindDistanceToCloserHero(pos);

    if (distance > 160.0f) {
        localCounter = 0;
        moveState = MOVEDOWN;
        return;
    }
    if (distance <= 100.0f &&
        AngleDifference(yaw, targetDirection) < 0.104719758f) {
        localCounter = 0;
        moveState = ATTACK_START;
    }
}

void XEnemy_Hammer::_ProcessFrame_AttackStart() {
    const float progress = static_cast<float>(localCounter) / 50.0f;
    pitch = (1.0f - std::cos(progress * (kPi * 0.5f))) * (kPi * 0.5f);

    if (localCounter == 20)
        PlayHammerSound(game, pos.z, 0x0277);

    if (localCounter < 50)
        return;

    PlayHammerSound(game, pos.z, 0x0276);
    game->camera->StartShaking(2.4f);
    CreateHammerImpact(game, pos, yaw, false);
    localCounter = 0;
    moveState = ATTACK_WAIT;
}

void XEnemy_Hammer::_ProcessFrame_AttackWait() {
    const float targetDirection = game->FindDirToCloserHero(pos);
    if (AngleDifference(yaw + kPi, targetDirection) < 0.209439516f) {
        localCounter = 0;
        moveState = BEHIND_START;
    } else if (localCounter >= 150) {
        localCounter = 0;
        moveState = ATTACK_END;
    }
}

void XEnemy_Hammer::_ProcessFrame_AttackEnd() {
    const float progress = static_cast<float>(localCounter) / 120.0f;
    pitch = (1.0f - progress) * (kPi * 0.5f);
    if (localCounter < 120)
        return;
    localCounter = 0;
    moveState = ALERT;
}

void XEnemy_Hammer::_ProcessFrame_BehindStart() {
    const float progress = static_cast<float>(localCounter) / 80.0f;
    pitch = std::cos(progress * (kPi * 0.5f)) * kPi - (kPi * 0.5f);

    if (localCounter == 20)
        PlayHammerSound(game, pos.z, 0x0277);

    if (localCounter < 80)
        return;

    PlayHammerSound(game, pos.z, 0x0276);
    game->camera->StartShaking(2.4f);
    CreateHammerImpact(game, pos, yaw, true);
    localCounter = 0;
    moveState = BEHIND_WAIT;
}

void XEnemy_Hammer::_ProcessFrame_BehindWait() {
    if (localCounter < 150)
        return;
    localCounter = 0;
    moveState = BEHIND_END;
}

void XEnemy_Hammer::_ProcessFrame_BehindEnd() {
    const float progress = static_cast<float>(localCounter) / 120.0f;
    pitch = (1.0f - progress) * (-kPi * 0.5f);
    if (localCounter < 120)
        return;
    localCounter = 0;
    moveState = ALERT;
}

XEnemy_NeedleFan::XEnemy_NeedleFan(XGameObject* _game, int _OID,
                                   const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON), fanBase(nullptr) {
    model = MakeEnemyModel(game, 0x017f);
    SetCollisionModel(model, 0x017d);
    shadow = new (std::nothrow) XShadowSimple(game, 55.0f);
    collideBox = MakeEnemyBox(game, 200.0f, 80.0f, startPos);

    fanBase = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x017e);
    if (fanBase != nullptr) {
        fanBase->SetPos(startPos);
        fanBase->UpdateWorldMatrix();
    }
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(startPos, 19.0f, 87.0f);

    yaw = 0.0f;
    _UpdateWorldMatrix();
    damagable = 0;
    liveState = NORMAL;
    moveState = ROTATE;
}

XEnemy_NeedleFan::~XEnemy_NeedleFan() {
    delete fanBase;
    fanBase = nullptr;
}

void XEnemy_NeedleFan::Render() {
    if (liveState == XEnemyBase::NON)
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

void XEnemy_NeedleFan::ProcessFrame() {
    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    if (moveState == ROTATE)
        _ProcessFrame_Rotate();

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_NeedleFan::_ProcessFrame_Rotate() {
    const float rate = static_cast<float>(
        game->app->GetLevelStatus().currentWorld);
    const float angularStep = (rate * 0.1f + 0.6f) * kDegreesToRadians;
    yaw = NormaliseAngle(yaw + angularStep);
}
