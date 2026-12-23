#include "recovered_enemy.hpp"

#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <cfloat>
#include <new>

namespace {
constexpr float kPi = 3.14159274f;
constexpr float kTwoPi = 6.28318548f;
constexpr float kDegreesToRadians = 0.0174532924f;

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

XEnemy_Bee::XEnemy_Bee(XGameObject* _game, int _OID,
                       const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : XEnemyBase(_game, _OID, _pos, _sizeType), moveState(NON),
      startPosY(0.0f), beeCounter(0), turnAround(0),
      targetPos{0.0f, 0.0f, 0.0f}, prevPosForWalk{0.0f, 0.0f, 0.0f} {
    float shadowScale;
    float boxWidth;
    float boxHeight;

    if (sizeType == SMALL) {
        const WORD frames[] = {0x0174, 0x0173, 0x0174};
        ConfigureEnemyModel(model, game, 0x0171, frames, 3, 0x0178);
        shadowScale = 31.0f;
        boxWidth = 31.0f;
        boxHeight = 55.0f;
        health = 2;
    } else {
        const WORD frames[] = {0x02b7, 0x02b6, 0x02b7};
        ConfigureEnemyModel(model, game, 0x02b8, frames, 3, 0x02b9);
        shadowScale = 62.0f;
        boxWidth = 62.0f;
        boxHeight = 110.0f;
        health = 0x33;
    }

    shadow = new (std::nothrow) XShadowSimple(game, shadowScale);
    ConfigureEnemyCollision(collideBox, game, boxWidth, boxHeight, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    startPosY = pos.y + 5.0f;
    _SetPosY(startPosY);
    _UpdateWorldMatrix();

    beeCounter = static_cast<unsigned int>(Random(80));
    damagable = 1;
    chasable = 1;
    liveState = NORMAL;
    moveState = WALK;
}

XEnemy_Bee::~XEnemy_Bee() {}

void XEnemy_Bee::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    ++beeCounter;
    frame = static_cast<int>((beeCounter >> 2) % 4);

    const float phase = static_cast<float>(beeCounter % 80) / 80.0f * kTwoPi;
    float desiredY = startPosY + std::sin(phase) * 4.0f;
    _UpdatePosY(desiredY);

    if (moveState == WALK)
        _ProcessFrame_Walk();

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Bee::_ProcessFrame_Walk() {
    constexpr unsigned int kTurnAroundFrames = 120;
    float moveStep = 0.5f;
    float turnStep = kDegreesToRadians;
    if (sizeType == KING) {
        moveStep *= 1.2f;
        turnStep *= 1.2f;
    }

    if (localCounter == 1) {
        prevPosForWalk = pos;
        targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    }

    float desiredDirection = dir;
    if (!turnAround &&
        game->FindDistanceToCloserHero(pos) < 120.0f) {
        XHeroBase* hero = game->GetCloserHero(pos);
        if (hero != nullptr)
            desiredDirection = FindDirectionXZ(pos, hero->GetPos());
        else
            desiredDirection = FindDirectionXZ(pos, targetPos);
    } else {
        desiredDirection = FindDirectionXZ(pos, targetPos);
    }
    dir = MakeAngleCloseTo_Constant(dir, desiredDirection, turnStep);
    yaw = dir;

    D3DVECTOR nextPos = pos;
    nextPos.x += std::sin(dir) * moveStep;
    nextPos.z += std::cos(dir) * moveStep;
    _UpdatePosX(nextPos.x);
    _UpdatePosZ(nextPos.z);

    if (localCounter >= kTurnAroundFrames) {
        turnAround = ApproxDistance(pos, prevPosForWalk) < 10.0f;
        localCounter = 0;
    }
}

XEnemy_Squid::XEnemy_Squid(XGameObject* _game, int _OID,
                           const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : XEnemyBase(_game, _OID, _pos, _sizeType), moveState(NON),
      prevPosForWalk{0.0f, 0.0f, 0.0f}, turnAround(0), waitFrames(0) {
    float shadowScale;
    float boxWidth;
    float boxHeight;

    if (sizeType == SMALL) {
        const WORD frames[] = {0x0161, 0x0162, 0x0160, 0x0175};
        ConfigureEnemyModel(model, game, 0x0162, frames, 4, 0x0176);
        shadowScale = 40.0f;
        boxWidth = 40.0f;
        boxHeight = 60.0f;
        health = 4;
    } else {
        const WORD frames[] = {0x02bb, 0x02ba, 0x02bc, 0x02bd};
        ConfigureEnemyModel(model, game, 0x02ba, frames, 4, 0x02be);
        shadowScale = 80.0f;
        boxWidth = 80.0f;
        boxHeight = 120.0f;
        health = 60;
    }

    shadow = new (std::nothrow) XShadowSimple(game, shadowScale);
    ConfigureEnemyCollision(collideBox, game, boxWidth, boxHeight, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    _UpdateWorldMatrix();

    damagable = 1;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Squid::~XEnemy_Squid() {}

void XEnemy_Squid::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WALK: _ProcessFrame_Walk(); break;
    case JUMP: _ProcessFrame_Jump(); break;
    case WAIT: _ProcessFrame_Wait(); break;
    case NON: default: break;
    }

    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Squid::_ProcessFrame_Walk() {
    constexpr unsigned int kWalkFrames = 0x69;
    float moveStep = 0.9f;
    if (sizeType == KING)
        moveStep *= 1.2f;

    if (localCounter == 1)
        prevPosForWalk = pos;

    frame = static_cast<int>(((localCounter / 15) + 1) % 4);

    D3DVECTOR nextPos = pos;
    nextPos.x += std::sin(dir) * moveStep;
    nextPos.z += std::cos(dir) * moveStep;
    _UpdatePosX(nextPos.x);
    _UpdatePosZ(nextPos.z);

    if (localCounter < kWalkFrames)
        return;

    if (ApproxDistance(pos, prevPosForWalk) < 15.0f) {
        turnAround = 1;
        localCounter = 0;
        moveState = JUMP;
        return;
    }

    localCounter = 0;
    moveState = Random(2) == 0 ? JUMP : WAIT;
}

void XEnemy_Squid::_ProcessFrame_Jump() {
    unsigned int jumpFrames = 90;
    float jumpHeight = 55.0f;
    if (sizeType == KING) {
        jumpFrames = 110;
        jumpHeight *= 1.7f;
    }

    if (localCounter == 1) {
        if (turnAround) {
            const float turn = (UnitRand() * 120.0f + 120.0f) *
                               kDegreesToRadians;
            dir = NormaliseAngle(dir + turn);
        } else {
            const D3DVECTOR target = _GenerateRandomPos();
            const float targetDirection = FindDirectionXZ(pos, target);
            dir = MakeAngleCloseTo_Constant(dir, targetDirection,
                                            2.09439516f);
            if (game->FindDistanceToCloserHero(pos) < 120.0f) {
                XHeroBase* hero = game->GetCloserHero(pos);
                if (hero != nullptr)
                    dir = FindDirectionXZ(pos, hero->GetPos());
            }
        }
    }

    frame = localCounter < jumpFrames / 2 ? 0 : 4;
    const float phase = static_cast<float>(localCounter) /
                        static_cast<float>(jumpFrames) * kPi;
    float desiredY = static_cast<float>(floorLevel) * 25.0f +
                     std::sin(phase) * jumpHeight;
    _UpdatePosY(desiredY);

    const float yawRate = sizeType == KING ? 0.03f : 0.05f;
    yaw = MakeAngleCloseTo(yaw, dir, yawRate, 0.0f, FLT_MAX);

    if (localCounter >= jumpFrames) {
        turnAround = 0;
        localCounter = 0;
        moveState = WALK;
    }
}

void XEnemy_Squid::_ProcessFrame_Wait() {
    if (localCounter == 1)
        waitFrames = static_cast<unsigned int>(Random(150) + 100);

    if (localCounter > waitFrames - 40)
        frame = 4;

    if (localCounter >= waitFrames) {
        localCounter = 0;
        moveState = JUMP;
    }
}

XEnemy_Wallaby::XEnemy_Wallaby(XGameObject* _game, int _OID,
                               const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : XEnemyBase(_game, _OID, _pos, _sizeType), moveState(NON),
      waitFrames(0), countdownHop(0), chaseHero(0), turnAround(0),
      targetPos{0.0f, 0.0f, 0.0f}, prevPosForHop{0.0f, 0.0f, 0.0f} {
    float shadowScale;
    float boxWidth;
    float boxHeight;

    if (sizeType == SMALL) {
        const WORD frames[] = {0x01a8, 0x01a9};
        ConfigureEnemyModel(model, game, 0x01a7, frames, 2, 0x01aa);
        shadowScale = 35.0f;
        boxWidth = 35.0f;
        boxHeight = 44.0f;
        health = 2;
    } else {
        const WORD frames[] = {0x01e6, 0x01e7};
        ConfigureEnemyModel(model, game, 0x01e5, frames, 2, 0x01e8);
        shadowScale = 70.0f;
        boxWidth = 70.0f;
        boxHeight = 88.0f;
        health = 0x2d;
    }

    shadow = new (std::nothrow) XShadowSimple(game, shadowScale);
    ConfigureEnemyCollision(collideBox, game, boxWidth, boxHeight, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    _UpdateWorldMatrix();

    chasable = 1;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Wallaby::~XEnemy_Wallaby() {}

void XEnemy_Wallaby::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case HOP: _ProcessFrame_Hop(); break;
    case WAIT: _ProcessFrame_Wait(); break;
    case NON: default: break;
    }

    yaw = MakeAngleCloseTo(yaw, dir, 0.1f, 0.0f, FLT_MAX);
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Wallaby::_ProcessFrame_Hop() {
    constexpr unsigned int kHopFrames = 80;
    constexpr unsigned int kFlightFrames = 70;
    float jumpHeight = 44.0f;
    float moveStep = 0.65f;
    float turnStep = 0.69813168f;
    if (sizeType == KING) {
        jumpHeight *= 1.5f;
        moveStep *= 1.5f;
        turnStep *= 1.2f;
    }

    if (localCounter == 1) {
        prevPosForHop = pos;
        float desiredDirection;
        if (!turnAround && chaseHero) {
            XHeroBase* hero = game->GetCloserHero(pos);
            desiredDirection = hero != nullptr
                ? FindDirectionXZ(pos, hero->GetPos())
                : FindDirectionXZ(pos, targetPos);
            turnStep *= 1.5f;
        } else {
            desiredDirection = FindDirectionXZ(pos, targetPos);
        }
        dir = MakeAngleCloseTo_Constant(dir, desiredDirection, turnStep);
    }

    const bool inFlight = localCounter < kFlightFrames;
    if (localCounter <= kFlightFrames) {
        frame = localCounter < kFlightFrames / 2 ? 1 : 2;
        const float targetPitch = localCounter < kFlightFrames / 2
            ? 0.17453292f : -0.209439516f;
        pitch = MakeAngleCloseTo(pitch, targetPitch, 0.1f, 0.0f, FLT_MAX);
    } else {
        frame = 0;
        pitch = MakeAngleCloseTo(pitch, 0.0f, 0.2f, 0.0f, FLT_MAX);
    }

    D3DVECTOR nextPos = pos;
    nextPos.x += std::sin(dir) * moveStep;
    nextPos.z += std::cos(dir) * moveStep;
    nextPos.y = static_cast<float>(floorLevel) * 25.0f;
    if (inFlight) {
        const float phase = static_cast<float>(localCounter) /
                            static_cast<float>(kFlightFrames) * kPi;
        nextPos.y += std::sin(phase) * jumpHeight;
    }
    _UpdatePosX(nextPos.x);
    _UpdatePosZ(nextPos.z);
    _UpdatePosY(nextPos.y);

    if (localCounter < kHopFrames)
        return;

    if (!turnAround && ApproxDistance(pos, prevPosForHop) < 10.0f) {
        turnAround = 1;
        localCounter = 0;
        moveState = WAIT;
        return;
    }

    --countdownHop;
    if (countdownHop <= 0) {
        turnAround = 0;
        localCounter = 0;
        moveState = WAIT;
    } else {
        localCounter = 0;
        moveState = HOP;
    }
}

void XEnemy_Wallaby::_ProcessFrame_Wait() {
    if (localCounter == 1)
        waitFrames = static_cast<unsigned int>(RandomI(60, 240, 1));

    if (localCounter < waitFrames)
        return;

    targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    chaseHero = game->FindDistanceToCloserHero(pos) < 120.0f;
    countdownHop = static_cast<int>(RandomI(2, 6, 1));
    localCounter = 0;
    moveState = HOP;
}

XEnemy_Mushroom::XEnemy_Mushroom(XGameObject* _game, int _OID,
                                 const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : XEnemyBase(_game, _OID, _pos, _sizeType), moveState(NON),
      waitFrames(0), countdownHop(0), chaseHero(0), turnAround(0),
      targetPos{0.0f, 0.0f, 0.0f}, prevPosForHop{0.0f, 0.0f, 0.0f} {
    float shadowScale;
    float boxWidth;
    float boxHeight;

    if (sizeType == SMALL) {
        const WORD frames[] = {0x025e, 0x025f};
        ConfigureEnemyModel(model, game, 0x025d, frames, 2, 0x0260);
        shadowScale = 37.0f;
        boxWidth = 37.0f;
        boxHeight = 48.0f;
        health = 3;
    } else {
        const WORD frames[] = {0x0286, 0x0287};
        ConfigureEnemyModel(model, game, 0x0285, frames, 2, 0x0288);
        shadowScale = 74.0f;
        boxWidth = 74.0f;
        boxHeight = 88.0f;
        health = 30;
    }

    shadow = new (std::nothrow) XShadowSimple(game, shadowScale);
    ConfigureEnemyCollision(collideBox, game, boxWidth, boxHeight, pos);

    dir = UnitRand() * kTwoPi;
    yaw = dir;
    _UpdateWorldMatrix();

    chasable = 1;
    liveState = NORMAL;
    moveState = WAIT;
}

XEnemy_Mushroom::~XEnemy_Mushroom() {}

void XEnemy_Mushroom::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case HOP: _ProcessFrame_Hop(); break;
    case WAIT: _ProcessFrame_Wait(); break;
    case NON: default: break;
    }

    yaw = MakeAngleCloseTo(yaw, dir, 0.1f, 0.0f, FLT_MAX);
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Mushroom::_ProcessFrame_Hop() {
    constexpr unsigned int kHopFrames = 85;
    constexpr unsigned int kFlightFrames = 80;
    float jumpHeight = 48.0f;
    float moveStep = 0.65f;
    float turnStep = 0.69813168f;
    if (sizeType == KING) {
        jumpHeight *= 1.5f;
        moveStep *= 1.5f;
        turnStep *= 1.25f;
    }

    if (localCounter == 1) {
        prevPosForHop = pos;
        float desiredDirection;
        if (!turnAround && chaseHero) {
            XHeroBase* hero = game->GetCloserHero(pos);
            desiredDirection = hero != nullptr
                ? FindDirectionXZ(pos, hero->GetPos())
                : FindDirectionXZ(pos, targetPos);
            turnStep *= 1.5f;
        } else {
            desiredDirection = FindDirectionXZ(pos, targetPos);
        }
        dir = MakeAngleCloseTo_Constant(dir, desiredDirection, turnStep);
    }

    const bool inFlight = localCounter < kFlightFrames;
    if (localCounter <= kFlightFrames) {
        frame = localCounter < kFlightFrames / 2 ? 1 : 2;
        const float targetPitch = localCounter < kFlightFrames / 2
            ? 0.17453292f : -0.209439516f;
        pitch = MakeAngleCloseTo(pitch, targetPitch, 0.1f, 0.0f, FLT_MAX);
    } else {
        frame = 0;
        pitch = MakeAngleCloseTo(pitch, 0.0f, 0.2f, 0.0f, FLT_MAX);
    }

    D3DVECTOR nextPos = pos;
    nextPos.x += std::sin(dir) * moveStep;
    nextPos.z += std::cos(dir) * moveStep;
    nextPos.y = static_cast<float>(floorLevel) * 25.0f;
    if (inFlight) {
        const float phase = static_cast<float>(localCounter) /
                            static_cast<float>(kFlightFrames) * kPi;
        nextPos.y += std::sin(phase) * jumpHeight;
    }
    _UpdatePosX(nextPos.x);
    _UpdatePosZ(nextPos.z);
    _UpdatePosY(nextPos.y);

    if (localCounter < kHopFrames)
        return;

    if (!turnAround && ApproxDistance(pos, prevPosForHop) < 10.0f) {
        turnAround = 1;
        localCounter = 0;
        moveState = WAIT;
        return;
    }

    --countdownHop;
    if (countdownHop <= 0) {
        turnAround = 0;
        localCounter = 0;
        moveState = WAIT;
    } else {
        localCounter = 0;
        moveState = HOP;
    }
}

void XEnemy_Mushroom::_ProcessFrame_Wait() {
    if (localCounter == 1)
        waitFrames = static_cast<unsigned int>(RandomI(50, 200, 1));

    if (localCounter < waitFrames)
        return;

    targetPos = turnAround ? _GenerateBehindPos() : _GenerateRandomPos();
    chaseHero = game->FindDistanceToCloserHero(pos) < 120.0f;
    countdownHop = static_cast<int>(RandomI(3, 5, 1));
    localCounter = 0;
    moveState = HOP;
}
