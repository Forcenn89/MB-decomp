#include "recovered_enemy.hpp"

#include "recovered_bullet.hpp"
#include "recovered_particle.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <cfloat>
#include <initializer_list>

namespace {
constexpr float kPi = 3.1415927410125732f;
constexpr float kTwoPi = 6.2831854820251465f;
constexpr float kWaterLevel = -38.0f;

void BeginSpline(JSpline& spline, int capacity,
                 std::initializer_list<const D3DVECTOR*> nodes,
                 bool mergeEnds, float& travel, float& travelSpeed,
                 float speedScale = 1.0f) {
    spline.Init(capacity);
    for (const D3DVECTOR* node : nodes)
        spline.AddNode(*node);
    if (mergeEnds)
        spline.MergeEnds();
    travel = 0.0f;
    travelSpeed = speedScale / spline.GetTotalDistance();
}

bool AdvanceSpline(JSpline& spline, float& travel, float travelSpeed,
                   D3DVECTOR& position) {
    travel += travelSpeed;
    if (travel > 1.0f)
        travel = 1.0f;
    position = spline.GetPosition(travel);
    return travel >= 1.0f;
}

} // namespace

XBoss_Dragon::XBoss_Dragon(XGameObject* _game, const D3DVECTOR& _pos)
    : XBossBase(_game, _pos), moveState(NON), flameState(NONFLAME),
      prevPos(_pos), swimCountDown(0), spline(), travel(0.0f),
      travelSpeed(0.0f), flameCounter(0), bodyShadow(nullptr),
      firstBody(nullptr), recIndex(0) {
    model = new JObject3DX(game->app->GetModelList(), 0x01d2);
    model->AppendFrame(0x020a);
    model->AppendFrame(0x020d);
    model->SetCollisionModel(0x020b);
    bodyShadow = new XShadow(game, 38.0f);
    collideBox = new XCollideBox(game->app, 60.0f, 40.0f);

    _InitFloorRefPos();
    _InitSwimRefPos1();
    _InitSwimRefPos2();
    _SetPos(swimRefPos1[0]);
    yaw = 0.0f;
    pitch = 0.0f;
    _UpdateWorldMatrix();

    firstBody = new XBoss_DragonBody(game, this, 1);
    for (int i = 0; i < 500; ++i) {
        posRec[i] = pos;
        yawRec[i] = yaw;
        pitchRec[i] = pitch;
    }

    healthSubMax = 4;
    healthSub = healthSubMax;
    explodeRadius = 85.0f;
    liveState = NORMAL;
    moveState = SWIM1;
    if (game->app->GetLevelStatus().currentWorld == 3)
        healthSubMax = 6;
}

XBoss_Dragon::~XBoss_Dragon() {
    spline.Deinit();
    delete bodyShadow;
    bodyShadow = nullptr;
    delete firstBody;
    firstBody = nullptr;
}

void XBoss_Dragon::Render() {
    if (firstBody != nullptr)
        firstBody->Render();
    if (liveState == XBossBase::NON || liveState == DEAD)
        return;

    model->SetCurrentFrame(frame);
    model->Render();
    if (bodyShadow != nullptr) {
        bodyShadow->SetPos(pos);
        bodyShadow->Render();
    }
    if (collideBox != nullptr)
        collideBox->Render();
}

void XBoss_Dragon::ProcessFrame() {
    if (firstBody != nullptr)
        firstBody->ProcessFrame();

    ++localCounter;
    if (liveState == XBossBase::NON)
        return;

    _CheckBattleStarted();
    _ProcessDamage();
    if (liveState == DEAD) {
        if (localCounter == 1) {
            game->particleList->CreateEnemyExplode(pos, 1);
            const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x026b, pos.z, lookAt.z);
        }
        if (localCounter > 16) {
            if (firstBody != nullptr)
                firstBody->StartDead();
            localCounter = 0;
            liveState = XBossBase::NON;
        }
        return;
    }

    prevPos = pos;
    switch (moveState) {
    case SWIM1:           _ProcessFrame_Swim1(); break;
    case SWIM2:           _ProcessFrame_Swim2(); break;
    case FLOORWAVE1:      _ProcessFrame_FloorWave1(); break;
    case FLOORWAVE2:      _ProcessFrame_FloorWave2(); break;
    case FLOORSTRAIGHT1:  _ProcessFrame_FloorStraight1(); break;
    case FLOORSTRAIGHT2:  _ProcessFrame_FloorStraight2(); break;
    default: break;
    }

    const float desiredYaw = FindDirectionXZ(prevPos, pos);
    yaw = MakeAngleCloseTo(yaw, desiredYaw, 0.1f, 0.0f, FLT_MAX);
    const float desiredPitch = -FindPitch(prevPos, pos);
    pitch = MakeAngleCloseTo(pitch, desiredPitch, 0.05f, 0.0f, FLT_MAX);
    _CheckSplash(prevPos, pos, 1);
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);

    posRec[recIndex] = pos;
    yawRec[recIndex] = yaw;
    pitchRec[recIndex] = pitch;
    recIndex = (recIndex + 1) % 500;
    ++flameCounter;

    switch (flameState) {
    case NONFLAME:
        frame = 0;
        break;
    case STARTFLAME:
        if (flameCounter < 15) {
            frame = 1;
        } else if (flameCounter < 50) {
            frame = 2;
        } else {
            const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x027a, pos.z, lookAt.z);
            flameCounter = 0;
            flameState = DOFLAME;
        }
        break;
    case DOFLAME:
        frame = 2;
        if (flameCounter % 5 == 1) {
            const float horizontal = 40.0f * std::cos(-pitch);
            D3DVECTOR flamePos = MakeD3DVector(
                pos.x + std::sin(yaw) * horizontal,
                pos.y + std::sin(-pitch) * 40.0f,
                pos.z + std::cos(yaw) * horizontal);
            game->bulletList->CreateFlame(flamePos, yaw, pitch);
        }
        break;
    case ENDFLAME:
        if (flameCounter < 35) {
            frame = 2;
        } else if (flameCounter < 50) {
            frame = 1;
        } else {
            flameCounter = 0;
            flameState = NONFLAME;
        }
        break;
    }
}

int XBoss_Dragon::CollisionCheck_Fire(const XHeroFire& fire) {
    if (XBossBase::CollisionCheck_Fire(fire))
        return 1;
    return firstBody != nullptr ? firstBody->CollisionCheck_Fire(fire) : 0;
}

void XBoss_Dragon::_CheckBattleStarted() {
    if (battleStarted)
        return;

    const float triggerZ = swimRefPos1[4].z;
    if (game->heroA->GetLiveState() == XHeroBase::NORMAL &&
        game->heroA->GetPos().z > triggerZ) {
        battleStarted = 1;
        return;
    }
    if (game->heroB->GetLiveState() == XHeroBase::NORMAL &&
        game->heroB->GetPos().z > triggerZ)
        battleStarted = 1;
}

void XBoss_Dragon::_InitFloorRefPos() {
    const float x = startPos.x - 80.0f;
    const float z = startPos.z + 200.0f;
    floorRefPos[0] = MakeD3DVector(x, 20.0f, z);
    floorRefPos[1] = MakeD3DVector(x, 20.0f, z + 80.0f);
    floorRefPos[2] = MakeD3DVector(x, 20.0f, z + 160.0f);
    floorRefPos[3] = MakeD3DVector(x, 20.0f, z + 240.0f);
    floorRefPos[4] = MakeD3DVector(x + 80.0f, 20.0f, z + 40.0f);
    floorRefPos[5] = MakeD3DVector(x + 80.0f, 20.0f, z + 120.0f);
    floorRefPos[6] = MakeD3DVector(x + 80.0f, 20.0f, z + 200.0f);
    floorRefPos[7] = MakeD3DVector(x + 160.0f, 20.0f, z);
    floorRefPos[8] = MakeD3DVector(x + 160.0f, 20.0f, z + 80.0f);
    floorRefPos[9] = MakeD3DVector(x + 160.0f, 20.0f, z + 160.0f);
    floorRefPos[10] = MakeD3DVector(x + 160.0f, 20.0f, z + 240.0f);
}

void XBoss_Dragon::_InitSwimRefPos1() {
    const float x = startPos.x;
    const float z = startPos.z;
    swimRefPos1[0] = MakeD3DVector(x - 80.0f, -30.0f, z - 80.0f);
    swimRefPos1[1] = MakeD3DVector(x - 80.0f, -70.0f, z);
    swimRefPos1[2] = MakeD3DVector(x - 80.0f, -30.0f, z + 80.0f);
    swimRefPos1[3] = MakeD3DVector(x, -70.0f, z - 160.0f);
    swimRefPos1[4] = MakeD3DVector(x, -70.0f, z + 160.0f);
    swimRefPos1[5] = MakeD3DVector(x + 80.0f, -30.0f, z - 80.0f);
    swimRefPos1[6] = MakeD3DVector(x + 80.0f, -70.0f, z);
    swimRefPos1[7] = MakeD3DVector(x + 80.0f, -30.0f, z + 80.0f);
}

void XBoss_Dragon::_InitSwimRefPos2() {
    const float x = startPos.x;
    const float z = startPos.z + 640.0f;
    swimRefPos2[0] = MakeD3DVector(x - 80.0f, -30.0f, z - 80.0f);
    swimRefPos2[1] = MakeD3DVector(x - 80.0f, -70.0f, z);
    swimRefPos2[2] = MakeD3DVector(x - 80.0f, -30.0f, z + 80.0f);
    swimRefPos2[3] = MakeD3DVector(x, -70.0f, z - 160.0f);
    swimRefPos2[4] = MakeD3DVector(x, -70.0f, z + 160.0f);
    swimRefPos2[5] = MakeD3DVector(x + 80.0f, -30.0f, z - 80.0f);
    swimRefPos2[6] = MakeD3DVector(x + 80.0f, -70.0f, z);
    swimRefPos2[7] = MakeD3DVector(x + 80.0f, -30.0f, z + 80.0f);
}

void XBoss_Dragon::_CheckSplash(const D3DVECTOR& previous,
                                const D3DVECTOR& next, int playSound) {
    if (!game->map->UseWater())
        return;

    const bool previousUnderWater = previous.y < kWaterLevel;
    const bool nextUnderWater = next.y < kWaterLevel;
    if (previousUnderWater == nextUnderWater)
        return;

    D3DVECTOR surfacePos = MakeD3DVector(next.x, kWaterLevel, next.z);
    game->particleList->CreateWaterWave(surfacePos, 1, playSound);
}

D3DVECTOR XBoss_Dragon::_GetRandomCenterPos() const {
    D3DVECTOR result = floorRefPos[5];
    switch (Random(5)) {
    case 1: result.x -= 40.0f; break;
    case 2: result.x += 40.0f; break;
    case 3:
    case 4: result.x += 80.0f; break;
    default: break;
    }
    return result;
}

void XBoss_Dragon::_StartFlame() {
    flameState = STARTFLAME;
    flameCounter = 0;
}

void XBoss_Dragon::_EndFlame() {
    flameState = ENDFLAME;
    flameCounter = 0;
}

void XBoss_Dragon::_ProcessFrame_Swim1() {
    if (localCounter == 1) {
        BeginSpline(spline, 9,
                    {&swimRefPos1[0], &swimRefPos1[1],
                     &swimRefPos1[2], &swimRefPos1[4], &swimRefPos1[7],
                     &swimRefPos1[6], &swimRefPos1[5], &swimRefPos1[3],
                     &swimRefPos1[0]}, true, travel, travelSpeed);
    }

    D3DVECTOR next;
    if (!AdvanceSpline(spline, travel, travelSpeed, next)) {
        _SetPos(next);
        return;
    }
    _SetPos(next);
    spline.Deinit();
    localCounter = 0;
    if (battleStarted) {
        moveState = Random(2) == 0 ? FLOORWAVE1 : FLOORSTRAIGHT1;
    } else {
        moveState = SWIM1;
    }
}

void XBoss_Dragon::_ProcessFrame_Swim2() {
    if (localCounter == 1) {
        BeginSpline(spline, 9,
                    {&swimRefPos2[2], &swimRefPos2[1], &swimRefPos2[0],
                     &swimRefPos2[3], &swimRefPos2[5], &swimRefPos2[6],
                     &swimRefPos2[7], &swimRefPos2[4], &swimRefPos2[2]},
                    true, travel, travelSpeed);
    }

    D3DVECTOR next;
    if (!AdvanceSpline(spline, travel, travelSpeed, next)) {
        _SetPos(next);
        return;
    }
    _SetPos(next);
    spline.Deinit();
    localCounter = 0;
    moveState = Random(2) == 0 ? FLOORWAVE2 : FLOORSTRAIGHT2;
}

void XBoss_Dragon::_ProcessFrame_FloorWave1() {
    if (localCounter == 1) {
        D3DVECTOR raised = swimRefPos1[2];
        raised.z += 60.0f;
        raised.y = 80.0f;
        BeginSpline(spline, 12,
                    {&pos, &swimRefPos1[1], &raised, &floorRefPos[0],
                     &floorRefPos[8], &floorRefPos[2], &floorRefPos[10],
                     &swimRefPos2[5], &swimRefPos2[6], &swimRefPos2[7],
                     &swimRefPos2[4], &swimRefPos2[2]}, false,
                    travel, travelSpeed);
    }

    D3DVECTOR next;
    if (!AdvanceSpline(spline, travel, travelSpeed, next)) {
        _SetPos(next);
        return;
    }
    _SetPos(next);
    spline.Deinit();
    localCounter = 0;
    moveState = SWIM2;
}

void XBoss_Dragon::_ProcessFrame_FloorWave2() {
    if (localCounter == 1) {
        D3DVECTOR raised = swimRefPos2[0];
        raised.z -= 60.0f;
        raised.y = 80.0f;
        BeginSpline(spline, 12,
                    {&pos, &swimRefPos2[1], &raised, &floorRefPos[3],
                     &floorRefPos[9], &floorRefPos[1], &floorRefPos[7],
                     &swimRefPos1[7], &swimRefPos1[6], &swimRefPos1[5],
                     &swimRefPos1[3], &swimRefPos1[0]}, false,
                    travel, travelSpeed);
    }

    D3DVECTOR next;
    if (!AdvanceSpline(spline, travel, travelSpeed, next)) {
        _SetPos(next);
        return;
    }
    _SetPos(next);
    spline.Deinit();
    localCounter = 0;
    moveState = SWIM1;
}

void XBoss_Dragon::_ProcessFrame_FloorStraight1() {
    if (localCounter == 1) {
        D3DVECTOR highStart = startPos;
        highStart.y = -70.0f;
        D3DVECTOR swimMid = swimRefPos1[4];
        swimMid.y = 60.0f;
        D3DVECTOR farMid = swimRefPos2[3];
        farMid.y = 20.0f;
        D3DVECTOR farStart = startPos;
        farStart.z += 640.0f;
        farStart.y = -70.0f;
        const D3DVECTOR randomCenter = _GetRandomCenterPos();
        BeginSpline(spline, 12,
                    {&pos, &swimRefPos1[1], &highStart, &swimMid,
                     &floorRefPos[4], &randomCenter, &floorRefPos[6],
                     &farMid, &farStart, &swimRefPos2[7],
                     &swimRefPos2[4], &swimRefPos2[2]}, false,
                    travel, travelSpeed);
    }

    const float oldTravel = travel;
    D3DVECTOR next;
    const bool finished = AdvanceSpline(spline, travel, travelSpeed, next);
    _SetPos(next);
    if (oldTravel < 0.2f && travel >= 0.2f)
        _StartFlame();
    if (oldTravel < 0.5f && travel >= 0.5f)
        _EndFlame();
    if (finished) {
        spline.Deinit();
        localCounter = 0;
        moveState = SWIM2;
    }
}

void XBoss_Dragon::_ProcessFrame_FloorStraight2() {
    if (localCounter == 1) {
        D3DVECTOR farStart = startPos;
        farStart.z += 640.0f;
        farStart.y = -70.0f;
        D3DVECTOR farMid = swimRefPos2[3];
        farMid.y = 60.0f;
        D3DVECTOR nearMid = swimRefPos1[4];
        nearMid.y = 20.0f;
        D3DVECTOR nearStart = startPos;
        nearStart.y = -70.0f;
        const D3DVECTOR randomCenter = _GetRandomCenterPos();
        BeginSpline(spline, 12,
                    {&pos, &swimRefPos2[1], &farStart, &farMid,
                     &floorRefPos[6], &randomCenter,
                     &floorRefPos[4], &nearMid, &nearStart,
                     &swimRefPos1[5], &swimRefPos1[3],
                     &swimRefPos1[0]}, false, travel, travelSpeed);
    }

    const float oldTravel = travel;
    D3DVECTOR next;
    const bool finished = AdvanceSpline(spline, travel, travelSpeed, next);
    _SetPos(next);
    if (oldTravel < 0.2f && travel >= 0.2f)
        _StartFlame();
    if (oldTravel < 0.5f && travel >= 0.5f)
        _EndFlame();
    if (finished) {
        spline.Deinit();
        localCounter = 0;
        moveState = SWIM1;
    }
}

XBoss_DragonBody::XBoss_DragonBody(XGameObject* _game, XBoss_Dragon* _head,
                                   int _ID)
    : XBossBase(_game, _head->pos), ID(_ID), bodyShadow(nullptr),
      head(_head), nextBody(nullptr) {
    const bool hasSegment = ID >= 1 && ID < 16;
    const bool isTail = ID == 16;
    if (hasSegment || isTail) {
        model = new JObject3DX(
            game->app->GetModelList(), isTail ? 0x01d1 : 0x01d3);
        model->SetCollisionModel(isTail ? 0x0209 : 0x020c);
    }
    if (hasSegment)
        nextBody = new XBoss_DragonBody(game, head, ID + 1);

    bodyShadow = new XShadow(game, 38.0f);
    collideBox = new XCollideBox(game->app, 45.0f, 40.0f);
    _SetPos(head->pos);
    yaw = head->yaw;
    pitch = head->pitch;
    _UpdateWorldMatrix();
    damagable = 0;
    liveState = NORMAL;
}

XBoss_DragonBody::~XBoss_DragonBody() {
    delete bodyShadow;
    bodyShadow = nullptr;
    delete nextBody;
    nextBody = nullptr;
}

void XBoss_DragonBody::Render() {
    if (nextBody != nullptr)
        nextBody->Render();
    if (liveState == NON || liveState == DEAD)
        return;

    model->Render();
    if (bodyShadow != nullptr) {
        bodyShadow->SetPos(pos);
        bodyShadow->Render();
    }
    if (collideBox != nullptr)
        collideBox->Render();
}

void XBoss_DragonBody::ProcessFrame() {
    if (nextBody != nullptr)
        nextBody->ProcessFrame();

    ++localCounter;
    if (liveState == NON)
        return;

    if (liveState == DEAD) {
        if (localCounter == 1) {
            game->particleList->CreateEnemyExplode(pos, 0);
            const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x026b, pos.z, lookAt.z);
        }
        if (localCounter > 16) {
            if (nextBody != nullptr) {
                nextBody->StartDead();
            } else {
                game->app->GetSoundList()->PlayMono(0x027c, 1.0f, 0);
            }
            localCounter = 0;
            liveState = XBossBase::NON;
        }
        return;
    }

    if (head->liveState != NORMAL)
        return;

    int index = (head->recIndex - ID * 28 + 500) % 500;
    const D3DVECTOR previous = pos;
    _SetPos(head->posRec[index]);
    yaw = head->yawRec[index];
    pitch = head->pitchRec[index];
    head->_CheckSplash(previous, pos, 0);
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

int XBoss_DragonBody::CollisionCheck_Fire(const XHeroFire& fire) {
    if (XBossBase::CollisionCheck_Fire(fire))
        return 1;
    return nextBody != nullptr ? nextBody->CollisionCheck_Fire(fire) : 0;
}

void XBoss_DragonBody::StartDead() {
    localCounter = 0;
    liveState = DEAD;
}

XBoss_Nest::XBoss_Nest(XGameObject* _game, const D3DVECTOR& _pos)
    : XBossBase(_game, _pos), moveState(WAIT), currentBirdIndex(0),
      refPosY(0.0f), rotSpeed(0.00174532924f), birdArray{} {
    model = new JObject3DX(game->app->GetModelList(), 0x028d);
    model->SetCollisionModel(0x028e);
    collideBox = new XCollideBox(game->app, 140.0f, 60.0f);
    pos.y += 12.0f;
    _SetPos(pos);
    _UpdateWorldMatrix();
    refPosY = pos.y;

    for (int i = 0; i < 40; ++i)
        birdArray[i] = new XBoss_Bird(game, this);

    explodeRadius = 85.0f;
    healthSubMax = 15;
    healthSub = healthSubMax;
    liveState = NORMAL;
    moveState = WAIT;
    if (game->app->GetLevelStatus().currentWorld == 3)
        healthSubMax = 20;
}

XBoss_Nest::~XBoss_Nest() {
    for (int i = 0; i < 40; ++i) {
        delete birdArray[i];
        birdArray[i] = nullptr;
    }
}

void XBoss_Nest::Render() {
    for (int i = 0; i < 40; ++i)
        birdArray[i]->Render();
    XBossBase::Render();
}

void XBoss_Nest::ProcessFrame() {
    XBossBase::ProcessFrame();
    if (liveState == NORMAL) {
        if (moveState == SHAKE)
            _ProcessFrame_Shake();
        yaw = NormaliseAngle(yaw - rotSpeed);
        _UpdateWorldMatrix();
        _CollisionCheck_Hero(*game->heroA);
        _CollisionCheck_Hero(*game->heroB);
    }
    for (int i = 0; i < 40; ++i)
        birdArray[i]->ProcessFrame();
}

void XBoss_Nest::_Damage() {
    XBossBase::_Damage();
    if (liveState == DEAD) {
        for (int i = 0; i < 40; ++i)
            birdArray[i]->StartDead();
        return;
    }

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(0x02a6, pos.z, lookAt.z);
    birdArray[currentBirdIndex]->StartAttack();
    currentBirdIndex = (currentBirdIndex + 1) % 40;
    rotSpeed += 0.000349065842f;
    localCounter = 0;
    moveState = SHAKE;
}

void XBoss_Nest::_ProcessFrame_Shake() {
    if (localCounter == 1) {
        for (int i = 0; i < 3; ++i) {
            const float angle = UnitRand() * kTwoPi;
            D3DVECTOR splash = MakeD3DVector(pos.x + std::sin(angle) * 40.0f,
                             kWaterLevel,
                             pos.z + std::cos(angle) * 40.0f);
            game->particleList->CreateWaterWave(splash, 1, 0);
        }
    }

    const float progress = static_cast<float>(localCounter) / 100.0f;
    const float amplitude = (1.0f - progress) * 3.5f;
    pos.y = refPosY + std::sin(kTwoPi * progress * 10.0f) * amplitude;
    _SetPos(pos);
    if (localCounter >= 100) {
        localCounter = 0;
        moveState = WAIT;
    }
}

XBoss_Bird::XBoss_Bird(XGameObject* _game, XBoss_Nest* _nest)
    : XBossBase(_game, _nest->GetPos()), moveState(WAIT), nest(_nest),
      bodyShadow(nullptr), spline(), birdCounter(0), travel(0.0f),
      travelSpeed(0.0f), targetPos(MakeD3DVector(0.0f, 0.0f, 0.0f)), chirpTimer(0) {
    model = new JObject3DX(game->app->GetModelList(), 0x0289);
    model->AppendFrame(0x028a);
    model->AppendFrame(0x028b);
    model->AppendFrame(0x028a);
    model->SetCollisionModel(0x028c);
    bodyShadow = new XShadow(game, 12.0f);
    collideBox = new XCollideBox(game->app, 20.0f, 20.0f);
    damagable = 0;
    liveState = NORMAL;
}

XBoss_Bird::~XBoss_Bird() {
    spline.Deinit();
    delete bodyShadow;
    bodyShadow = nullptr;
}

void XBoss_Bird::Render() {
    if (liveState == NON)
        return;

    model->SetCurrentFrame(frame);
    model->Render();
    if (bodyShadow != nullptr) {
        bodyShadow->SetPos(pos);
        bodyShadow->Render();
    }
    if (collideBox != nullptr)
        collideBox->Render();
}

void XBoss_Bird::ProcessFrame() {
    ++localCounter;
    if (liveState == NON)
        return;

    if (liveState == NORMAL) {
        ++birdCounter;
        switch (moveState) {
        case WAIT:          _ProcessFrame_Wait(); break;
        case GO:            _ProcessFrame_Go(); break;
        case ATTACK_HERO:   _ProcessFrame_AttackHero(); break;
        case FLY_ABOVE_NEST:_ProcessFrame_FlyAboveNest(); break;
        case BACK_TO_NEST:  _ProcessFrame_BackToNest(); break;
        }
        frame = static_cast<int>((birdCounter / 3) % 4);
        _UpdateWorldMatrix();
        _CollisionCheck_Hero(*game->heroA);
        _CollisionCheck_Hero(*game->heroB);
        return;
    }

    if (liveState == DEAD) {
        game->particleList->CreateEnemyExplode(pos, 0);
        localCounter = 0;
        liveState = NON;
    }
}

void XBoss_Bird::StartAttack() {
    if (moveState != WAIT)
        return;
    localCounter = 0;
    moveState = GO;
}

void XBoss_Bird::StartDead() {
    localCounter = 0;
    liveState = moveState == WAIT ? NON : DEAD;
}

void XBoss_Bird::_ProcessFrame_Wait() {}

void XBoss_Bird::_ProcessFrame_Go() {
    if (localCounter == 1) {
        D3DVECTOR nestPos = nest->GetPos();
        D3DVECTOR nestLow = nestPos;
        nestLow.y += 60.0f;
        D3DVECTOR nestHigh = nestPos;
        nestHigh.y += 120.0f;
        D3DVECTOR ring = nestPos;
        const float angle = UnitRand() * kTwoPi;
        ring.x += std::sin(angle) * 60.0f;
        ring.z += std::cos(angle) * 60.0f;
        ring.y += 100.0f;
        BeginSpline(spline, 4,
                    {&nestPos, &nestLow, &nestHigh, &ring}, false,
                    travel, travelSpeed, 1.8f);
    }

    D3DVECTOR next;
    const bool finished = AdvanceSpline(spline, travel, travelSpeed, next);
    const D3DVECTOR previous = pos;
    _SetPos(next);
    const float desiredYaw = FindDirectionXZ(previous, pos);
    yaw = MakeAngleCloseTo(yaw, desiredYaw, 0.16f, 0.0f, FLT_MAX);
    const float desiredPitch = -FindPitch(previous, pos);
    pitch = MakeAngleCloseTo(pitch, desiredPitch, 0.08f, 0.0f, FLT_MAX);
    if (finished) {
        spline.Deinit();
        localCounter = 0;
        moveState = ATTACK_HERO;
    }
}

void XBoss_Bird::_ProcessFrame_AttackHero() {
    constexpr unsigned int kDuration = 1800;
    constexpr unsigned int kTargetRefresh = 130;
    constexpr float kWallGap = 5.0f;
    constexpr float kFloorGap = 5.0f;
    constexpr float kMaxPitch = 0.7853981852531433f;

    if (localCounter == 1) {
        chirpTimer = static_cast<int>(RandomI(100, 300, 1));
        _UpdateTargetPos_Hero();
    }

    const float desiredYaw = FindDirectionXZ(pos, targetPos);
    yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw, 0.0349065848f);
    float desiredPitch = -FindPitch(pos, targetPos);
    if (desiredPitch < -kMaxPitch)
        desiredPitch = -kMaxPitch;
    else if (desiredPitch > kMaxPitch)
        desiredPitch = kMaxPitch;
    pitch = MakeValueCloseTo_Constant(pitch, desiredPitch, 0.0174532924f);

    float distanceFactor = ApproxDistanceXZ(pos, targetPos) / 160.0f;
    if (distanceFactor > 1.0f)
        distanceFactor = 1.0f;
    const float moveSpeed = 0.8f + distanceFactor;
    const float horizontal = moveSpeed * std::cos(-pitch);
    D3DVECTOR next = MakeD3DVector(pos.x + std::sin(yaw) * horizontal,
                   pos.y + std::sin(-pitch) * moveSpeed,
                   pos.z + std::cos(yaw) * horizontal);
    _LimitPosition_Wall(next, kWallGap);
    _LimitPosition_Floor(next, kFloorGap);
    _SetPos(next);

    --chirpTimer;
    if (chirpTimer <= 0) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a5, pos.z, lookAt.z);
        chirpTimer = static_cast<int>(RandomI(100, 300, 1));
    }
    if (localCounter % kTargetRefresh == 0)
        _UpdateTargetPos_Hero();
    if (localCounter >= kDuration) {
        localCounter = 0;
        moveState = FLY_ABOVE_NEST;
    }
}

void XBoss_Bird::_ProcessFrame_FlyAboveNest() {
    constexpr unsigned int kDuration = 400;
    constexpr unsigned int kTargetRefresh = 130;
    constexpr float kWallGap = 5.0f;
    constexpr float kFloorGap = 5.0f;
    constexpr float kMaxPitch = 0.7853981852531433f;

    if (localCounter == 1)
        _UpdateTargetPos_Nest();

    const float desiredYaw = FindDirectionXZ(pos, targetPos);
    yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw, 0.0349065848f);
    float desiredPitch = -FindPitch(pos, targetPos);
    if (desiredPitch < -kMaxPitch)
        desiredPitch = -kMaxPitch;
    else if (desiredPitch > kMaxPitch)
        desiredPitch = kMaxPitch;
    pitch = MakeValueCloseTo_Constant(pitch, desiredPitch, 0.0174532924f);

    float distanceFactor = ApproxDistanceXZ(pos, targetPos) / 160.0f;
    if (distanceFactor > 1.0f)
        distanceFactor = 1.0f;
    const float moveSpeed = 0.8f + distanceFactor;
    const float horizontal = moveSpeed * std::cos(-pitch);
    D3DVECTOR next = MakeD3DVector(pos.x + std::sin(yaw) * horizontal,
                   pos.y + std::sin(-pitch) * moveSpeed,
                   pos.z + std::cos(yaw) * horizontal);
    _LimitPosition_Wall(next, kWallGap);
    _LimitPosition_Floor(next, kFloorGap);
    _SetPos(next);

    if (localCounter % kTargetRefresh == 0)
        _UpdateTargetPos_Nest();
    if (localCounter >= kDuration) {
        localCounter = 0;
        moveState = BACK_TO_NEST;
    }
}

void XBoss_Bird::_ProcessFrame_BackToNest() {
    if (localCounter == 1) {
        D3DVECTOR start = pos;
        D3DVECTOR arc = pos;
        const float horizontal = 30.0f * std::cos(-pitch);
        arc.x += std::sin(yaw) * horizontal;
        arc.y += std::sin(-pitch) * 30.0f;
        arc.z += std::cos(yaw) * horizontal;
        D3DVECTOR highNest = nest->GetPos();
        highNest.y += 100.0f;
        D3DVECTOR lowNest = nest->GetPos();
        lowNest.y += 60.0f;
        const D3DVECTOR& nestCenter = nest->GetPos();
        BeginSpline(spline, 5,
                    {&start, &arc, &highNest, &lowNest, &nestCenter}, false,
                    travel, travelSpeed, 1.2f);
    }

    D3DVECTOR next;
    const bool finished = AdvanceSpline(spline, travel, travelSpeed, next);
    const D3DVECTOR previous = pos;
    _LimitPosition_Wall(next, 5.0f);
    _LimitPosition_Floor(next, 5.0f);
    _SetPos(next);
    const float desiredYaw = FindDirectionXZ(previous, pos);
    yaw = MakeAngleCloseTo(yaw, desiredYaw, 0.16f, 0.0f, FLT_MAX);
    const float desiredPitch = -FindPitch(previous, pos);
    pitch = MakeAngleCloseTo(pitch, desiredPitch, 0.08f, 0.0f, FLT_MAX);
    if (finished) {
        spline.Deinit();
        localCounter = 0;
        moveState = WAIT;
    }
}

void XBoss_Bird::_LimitPosition_Wall(D3DVECTOR& position, float gapFromWall) {
    const float maxCoordinate = 200.0f - gapFromWall;
    if (position.x < gapFromWall)
        position.x = gapFromWall;
    else if (position.x > maxCoordinate)
        position.x = maxCoordinate;
    if (position.z < gapFromWall)
        position.z = gapFromWall;
}

void XBoss_Bird::_LimitPosition_Floor(D3DVECTOR& position, float gapFromFloor) {
    if (position.y < gapFromFloor)
        position.y = gapFromFloor;
}

void XBoss_Bird::_UpdateTargetPos_Hero() {
    constexpr float kTargetRadius = 50.0f;
    constexpr float kWallGap = 30.0f;
    constexpr float kFloorGap = 5.0f;
    const float theta = UnitRand() * kTwoPi;
    const float phi = RandomF(0.2f, 1.0f) * (kPi * 0.5f) - (kPi * 0.5f);
    XHeroBase* hero = game->GetCloserHero(nest->GetPos());
    targetPos = hero->GetCenterPos();
    const float horizontal = kTargetRadius * std::cos(phi);
    targetPos.x += std::sin(theta) * horizontal;
    targetPos.y += std::sin(phi) * kTargetRadius;
    targetPos.z += std::cos(theta) * horizontal;
    _LimitPosition_Wall(targetPos, kWallGap);
    _LimitPosition_Floor(targetPos, kFloorGap);
}

void XBoss_Bird::_UpdateTargetPos_Nest() {
    constexpr float kTargetRadius = 60.0f;
    constexpr float kTargetHeight = 80.0f;
    constexpr float kWallGap = 30.0f;
    constexpr float kFloorGap = 5.0f;
    const float theta = UnitRand() * kTwoPi;
    const float phi = RandomF(0.2f, 1.0f) * (kPi * 0.5f);
    targetPos = nest->GetPos();
    const float horizontal = kTargetRadius * std::cos(phi);
    targetPos.x += std::sin(theta) * horizontal;
    targetPos.y += std::sin(phi) * kTargetRadius + kTargetHeight;
    targetPos.z += std::cos(theta) * horizontal;
    _LimitPosition_Wall(targetPos, kWallGap);
    _LimitPosition_Floor(targetPos, kFloorGap);
}
