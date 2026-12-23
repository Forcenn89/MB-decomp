#include "recovered_enemy.hpp"

#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cfloat>
#include <cmath>
#include <new>

namespace {
constexpr float kPi = 3.14159274f;
constexpr float kTwoPi = 6.28318548f;

void ConfigureEnemyModel(JObject3DX*& model, XGameObject* game,
                         WORD modelId, const WORD* frames,
                         unsigned int frameCount, WORD collisionModelId) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), modelId);
    if (model == nullptr)
        return;
    for (unsigned int i = 0; i < frameCount; ++i)
        model->AppendFrame(frames[i]);
    model->SetCollisionModel(collisionModelId);
}

void ConfigureEnemyCollision(XCollideBox*& box, XGameObject* game,
                             float width, float height,
                             const D3DVECTOR& pos) {
    box = new (std::nothrow) XCollideBox(game->app, width, height);
    if (box != nullptr)
        box->SetPos(pos);
}

} // namespace

XEnemy_Turtle::XEnemy_Turtle(XGameObject* _game, int _OID,
                             const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON), walkCounter(0),
      turnAround(0), targetPos{0.0f, 0.0f, 0.0f},
      prevPosForWalk{0.0f, 0.0f, 0.0f} {
    const WORD frames[] = {0x01b1, 0x01b0, 0x01b2, 0x01b3};
    ConfigureEnemyModel(model, game, 0x01b0, frames, 4, 0x01b6);
    shadow = new (std::nothrow) XShadowSimple(game, 34.0f);
    ConfigureEnemyCollision(collideBox, game, 30.6f, 24.3f, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    const D3DVECTOR modelScale = MakeD3DVector(0.9f, 0.9f, 0.9f);
    if (model != nullptr)
        model->SetScale(modelScale);
    _UpdateWorldMatrix();

    health = 0x1869f;
    chasable = 1;
    liveState = NORMAL;
    moveState = WALK;
}

XEnemy_Turtle::~XEnemy_Turtle() {}

void XEnemy_Turtle::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WALK: _ProcessFrame_Walk(); break;
    case WAIT: _ProcessFrame_Wait(); break;
    case SHIELD: _ProcessFrame_Shield(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Turtle::_Damage(const D3DVECTOR& /*damagePos*/) {
    localCounter = 0;
    moveState = SHIELD;
}

void XEnemy_Turtle::_ProcessFrame_Walk() {
    constexpr unsigned int kWalkFrames = 150;
    constexpr float kMoveStep = 0.4f;
    constexpr float kTurnStep = 0.0139626339f;

    if (localCounter == 1) {
        prevPosForWalk = pos;
        targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    }

    ++walkCounter;
    frame = static_cast<int>(((walkCounter / 10) + 1) % 4);

    float desiredDirection;
    if (!turnAround && game->FindDistanceToCloserHero(pos) < 120.0f) {
        XHeroBase* hero = game->GetCloserHero(pos);
        desiredDirection = FindDirectionXZ(pos, hero->GetPos());
    } else {
        desiredDirection = FindDirectionXZ(pos, targetPos);
    }
    dir = MakeAngleCloseTo_Constant(dir, desiredDirection, kTurnStep);
    yaw = dir;

    D3DVECTOR next = pos;
    next.x += std::sin(dir) * kMoveStep;
    next.z += std::cos(dir) * kMoveStep;
    _UpdatePosX(next.x);
    _UpdatePosZ(next.z);

    if (localCounter >= kWalkFrames) {
        turnAround = ApproxDistance(pos, prevPosForWalk) < 10.0f;
        localCounter = 0;
    }
}

void XEnemy_Turtle::_ProcessFrame_Wait() {
    constexpr unsigned int kWaitFrames = 50;
    if (localCounter == 1)
        frame = 0;

    if (localCounter < kWaitFrames)
        return;

    walkCounter = 0;
    localCounter = 0;
    moveState = WALK;
}

void XEnemy_Turtle::_ProcessFrame_Shield() {
    constexpr unsigned int kShieldFrames = 0x258;
    if (localCounter == 1)
        frame = 4;

    if (localCounter < kShieldFrames)
        return;

    localCounter = 0;
    moveState = WAIT;
}

XEnemy_Kiwi::XEnemy_Kiwi(XGameObject* _game, int _OID,
                         const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), moveState(NON), waitFrames(0),
      turnAround(0), chaseHeroCount(0), targetPos{0.0f, 0.0f, 0.0f},
      prevPos{0.0f, 0.0f, 0.0f} {
    const WORD frames[] = {0x01b4, 0x01ad, 0x01af};
    ConfigureEnemyModel(model, game, 0x01ad, frames, 3, 0x01b5);
    shadow = new (std::nothrow) XShadowSimple(game, 40.0f);
    ConfigureEnemyCollision(collideBox, game, 40.0f, 40.0f, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    _UpdateWorldMatrix();

    health = 4;
    chasable = 1;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Kiwi::~XEnemy_Kiwi() {}

void XEnemy_Kiwi::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WAIT: _ProcessFrame_Wait(); break;
    case WALK: _ProcessFrame_Walk(); break;
    case RUN: _ProcessFrame_Run(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Kiwi::_Damage(const D3DVECTOR& damagePos) {
    XEnemyBase::_Damage(damagePos);
    localCounter = 0;
    moveState = RUN;
}

void XEnemy_Kiwi::_ProcessFrame_Wait() {
    if (localCounter == 1) {
        frame = 0;
        waitFrames = static_cast<unsigned int>(RandomI(100, 200, 1));
    }

    if (_IsHeroClose()) {
        localCounter = 0;
        moveState = RUN;
        return;
    }

    if (localCounter >= waitFrames) {
        localCounter = 0;
        moveState = WALK;
    }
}

void XEnemy_Kiwi::_ProcessFrame_Walk() {
    constexpr unsigned int kWalkFrames = 0x7f;
    constexpr float kMoveStep = 0.5f;
    constexpr float kTurnStep = 0.0139626339f;

    if (localCounter == 1) {
        prevPos = pos;
        targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    }

    frame = static_cast<int>(((localCounter >> 4) + 1) % 4);
    const float targetDirection = FindDirectionXZ(pos, targetPos);
    dir = MakeAngleCloseTo_Constant(dir, targetDirection, kTurnStep);
    yaw = dir;

    D3DVECTOR next = pos;
    next.x += std::sin(dir) * kMoveStep;
    next.z += std::cos(dir) * kMoveStep;
    _UpdatePosX(next.x);
    _UpdatePosZ(next.z);

    if (_IsHeroClose()) {
        localCounter = 0;
        moveState = RUN;
        return;
    }

    if (localCounter < kWalkFrames)
        return;

    turnAround = ApproxDistance(pos, prevPos) < 10.0f;
    if (turnAround) {
        localCounter = 0;
        moveState = WAIT;
    } else if (Random(3) == 0) {
        localCounter = 0;
        moveState = WAIT;
    } else {
        localCounter = 0;
        moveState = WALK;
    }
}

void XEnemy_Kiwi::_ProcessFrame_Run() {
    constexpr unsigned int kRunFrames = 0x5f;
    constexpr float kMoveStep = 1.3f;
    constexpr float kTurnStep = 0.052359879f;

    if (localCounter == 1)
        prevPos = pos;

    frame = static_cast<int>(((localCounter / 6) + 1) % 4);
    XHeroBase* hero = game->GetCloserHero(pos);
    float desiredDirection = FindDirectionXZ(pos, hero->GetPos());
    // When the enemy has recently turned around because it was stuck, it
    // closes on the hero; otherwise the extra half-turn makes it flee.
    if (!turnAround)
        desiredDirection += kPi;
    dir = MakeAngleCloseTo_Constant(dir, desiredDirection, kTurnStep);
    yaw = dir;

    D3DVECTOR next = pos;
    next.x += std::sin(dir) * kMoveStep;
    next.z += std::cos(dir) * kMoveStep;
    _UpdatePosX(next.x);
    _UpdatePosZ(next.z);

    if (localCounter < kRunFrames)
        return;

    if (!turnAround)
        turnAround = ApproxDistance(pos, prevPos) < 10.0f;

    if (turnAround || _IsHeroClose())
        moveState = RUN;
    else
        moveState = WAIT;
    localCounter = 0;
}

int XEnemy_Kiwi::_IsHeroClose() {
    return game->FindDistanceToCloserHero(pos) < 80.0f;
}

XEnemy_Ghost::XEnemy_Ghost(XGameObject* _game, int _OID,
                           const D3DVECTOR& _pos)
    : XEnemyBase(_game, _OID, _pos, SMALL), ghostShadow(nullptr),
      moveState(NON), ghostPos{0.0f, 0.0f, 0.0f},
      damagePos{0.0f, 0.0f, 0.0f}, offsetCounter(0), startAttackTimer(0),
      turnAround(0), offsetY(0.0f), targetPos{0.0f, 0.0f, 0.0f},
      prevPosForWalk{0.0f, 0.0f, 0.0f}, flinchSpeed(0.0f) {
    const WORD frames[] = {0x01df};
    ConfigureEnemyModel(model, game, 0x01de, frames, 1, 0x01e0);
    ghostShadow = new (std::nothrow) XShadow(game, 27.2f);
    ConfigureEnemyCollision(collideBox, game, 27.2f, 36.0f, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    ghostPos = pos;
    ghostPos.y += 80.0f;
    _SetPos(ghostPos);
    const D3DVECTOR modelScale = MakeD3DVector(0.8f, 0.8f, 0.8f);
    if (model != nullptr)
        model->SetScale(modelScale);
    _UpdateWorldMatrix();

    offsetCounter = static_cast<unsigned int>(Random(120));
    startAttackTimer = static_cast<unsigned int>(RandomI(600, 1000, 1));
    health = 0x1869f;
    chasable = 1;
    collidable = 0;
    liveState = NORMAL;
    moveState = WALK;
}

XEnemy_Ghost::~XEnemy_Ghost() {
    delete ghostShadow;
    ghostShadow = nullptr;
}

void XEnemy_Ghost::Render() {
    if (liveState == NON || !game->camera->IsVisible(pos))
        return;

    if (ghostShadow != nullptr) {
        ghostShadow->SetPos(pos);
        ghostShadow->Render();
    }
    if (model != nullptr) {
        model->SetCurrentFrame(frame);
        model->Render();
    }
    if (collideBox != nullptr)
        collideBox->Render();
}

void XEnemy_Ghost::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WALK: _ProcessFrame_Walk(); break;
    case WARNING: _ProcessFrame_Warning(); break;
    case ATTACK: _ProcessFrame_Attack(); break;
    case FLINCH: _ProcessFrame_Flinch(); break;
    case NON: default: break;
    }

    if (moveState == WALK) {
        offsetCounter = (offsetCounter + 1) % 120;
        const float phase = static_cast<float>(offsetCounter) / 120.0f * kTwoPi;
        offsetY = std::sin(phase) * 5.0f;
    }

    _SetPosX(ghostPos.x);
    _SetPosZ(ghostPos.z);
    const float baseY = ghostPos.y + offsetY;
    _SetPosY(baseY);
    if (model != nullptr) {
        const D3DVECTOR modelScale = MakeD3DVector(0.8f, 0.8f, 0.8f);
        model->SetScale(modelScale);
    }
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Ghost::_Damage(const D3DVECTOR& _damagePos) {
    damagePos = _damagePos;
    localCounter = 0;
    moveState = FLINCH;
}

void XEnemy_Ghost::_UpdatePosX_Ghost(float& desiredX) {
    ghostPos.x = desiredX;
}

void XEnemy_Ghost::_UpdatePosZ_Ghost(float& desiredZ) {
    ghostPos.z = desiredZ;
}

void XEnemy_Ghost::_ProcessFrame_Walk() {
    constexpr unsigned int kWalkFrames = 120;
    constexpr float kMoveStep = 0.4f;
    constexpr float kTurnStep = 0.0104719754f;

    if (localCounter == 1) {
        yaw = dir;
        frame = 0;
        prevPosForWalk = pos;
        targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    }

    const float targetDirection = FindDirectionXZ(ghostPos, targetPos);
    dir = MakeAngleCloseTo_Constant(dir, targetDirection, kTurnStep);
    yaw = dir;

    D3DVECTOR next = ghostPos;
    next.x += std::sin(dir) * kMoveStep;
    next.z += std::cos(dir) * kMoveStep;
    _UpdatePosX_Ghost(next.x);
    _UpdatePosZ_Ghost(next.z);

    if (startAttackTimer > 0)
        --startAttackTimer;

    if (!turnAround && startAttackTimer == 0 &&
        game->FindDistanceToCloserHero(pos) < 120.0f) {
        localCounter = 0;
        moveState = WARNING;
        return;
    }

    if (localCounter >= kWalkFrames) {
        turnAround = ApproxDistance(pos, prevPosForWalk) < 10.0f;
        localCounter = 0;
    }
}

void XEnemy_Ghost::_ProcessFrame_Warning() {
    constexpr unsigned int kWarningFrames = 80;
    XHeroBase* hero = game->GetCloserHero(pos);
    dir = FindDirectionXZ(ghostPos, hero->GetPos());
    yaw = MakeAngleCloseTo(yaw, dir, 0.08f, 0.0f, FLT_MAX);

    if (localCounter >= kWarningFrames) {
        localCounter = 0;
        moveState = ATTACK;
    }
}

void XEnemy_Ghost::_ProcessFrame_Attack() {
    constexpr unsigned int kAttackFrames = 0xa0;
    constexpr float kMoveStep = 0.75f;

    if (localCounter == 1) {
        const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02b4, pos.z, cameraPos.z);
        frame = 1;
        XHeroBase* hero = game->GetCloserHero(pos);
        dir = FindDirectionXZ(ghostPos, hero->GetPos());
    }

    D3DVECTOR next = ghostPos;
    next.x += std::sin(dir) * kMoveStep;
    next.z += std::cos(dir) * kMoveStep;
    _UpdatePosX_Ghost(next.x);
    _UpdatePosZ_Ghost(next.z);

    const float phase = static_cast<float>(localCounter) /
                        static_cast<float>(kAttackFrames) * kPi;
    ghostPos.y = (1.0f - std::sin(phase)) * 80.0f;
    yaw = MakeAngleCloseTo(yaw, dir + kPi, 0.08f, 0.0f, FLT_MAX);

    if (localCounter >= kAttackFrames) {
        startAttackTimer = static_cast<unsigned int>(RandomI(600, 800, 1));
        localCounter = 0;
        moveState = WALK;
    }
}

void XEnemy_Ghost::_ProcessFrame_Flinch() {
    constexpr unsigned int kFlinchFrames = 0x28;
    constexpr float kInitialSpeed = 2.8f;
    constexpr float kDeceleration = 0.07f;

    if (localCounter == 1) {
        frame = 1;
        flinchSpeed = kInitialSpeed;
        dir = FindDirectionXZ(ghostPos, damagePos) + kPi;
    }

    flinchSpeed -= kDeceleration;
    if (flinchSpeed < 0.0f)
        flinchSpeed = 0.0f;

    D3DVECTOR next = ghostPos;
    next.x += std::sin(dir) * flinchSpeed;
    next.z += std::cos(dir) * flinchSpeed;
    _UpdatePosX_Ghost(next.x);
    _UpdatePosZ_Ghost(next.z);
    ghostPos.y = MakeValueCloseTo(ghostPos.y, 80.0f, 0.1f, 0.5f, FLT_MAX);
    yaw = MakeAngleCloseTo(yaw, dir + kPi, 0.08f, 0.0f, FLT_MAX);

    // The original comparison has an ordered-equality branch: the flinch
    // timer completes only when the stored flight height is exactly 80.
    if (localCounter >= kFlinchFrames && ghostPos.y == 80.0f) {
        startAttackTimer = static_cast<unsigned int>(RandomI(400, 600, 1));
        localCounter = 0;
        moveState = WALK;
    }
}
