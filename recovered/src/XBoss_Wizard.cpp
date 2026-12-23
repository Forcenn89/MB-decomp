#include "recovered_enemy.hpp"

#include "recovered_bullet.hpp"
#include "recovered_particle.hpp"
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

XBoss_Wizard::XBoss_Wizard(XGameObject* _game, const D3DVECTOR& _pos)
    : XBossBase(_game, _pos),
      moveState(HIDE),
      rotateState(GET_FASTER),
      posState(RIGHT),
      bodyShadow(new XShadow(_game, 39.9000015f)),
      blade(new XBoss_WizardBlade(_game, this)),
      wand(new XBoss_WizardWand(_game, this)),
      toPos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      fromPos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      rotateAngle(0.0f),
      rotateSpeed(0.0f),
      rotateRadius(0.0f),
      subLocalCounter(0),
      offsetCounter(0),
      roarSoundPlayed(0) {
    model = new JObject3DX(_game->app->GetModelList(), 0x0298);
    model->AppendFrame(0x0299);
    model->AppendFrame(0x0298);
    model->AppendFrame(0x029a);
    model->SetCollisionModel(0x0296);

    collideBox = new XCollideBox(_game->app, 80.0f, 200.0f);
    yaw = kPi;
    pos = GetRefPos(RIGHT);
    pos.y = -300.0f;
    _SetPos(pos);
    _UpdateWorldMatrix();

    explodeRadius = 80.0f;
    healthSubMax = 40;
    healthSub = healthSubMax;
    liveState = NORMAL;
    moveState = HIDE;
    posState = RIGHT;
}

XBoss_Wizard::~XBoss_Wizard() {
    delete bodyShadow;
    bodyShadow = nullptr;
    delete blade;
    blade = nullptr;
    delete wand;
    wand = nullptr;
}

void XBoss_Wizard::Render() {
    if (liveState == NON || liveState == DEAD)
        return;

    model->SetCurrentFrame(frame);
    model->Render();
    bodyShadow->SetPos(pos);
    bodyShadow->Render();
    if (collideBox != nullptr)
        collideBox->Render();

    if (moveState == BLADE)
        blade->Render();
    else if (moveState == WAND)
        wand->Render();
}

void XBoss_Wizard::ProcessFrame() {
    XBossBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    frame = static_cast<int>((localCounter / 3) % 4);
    switch (moveState) {
    case HIDE:    _ProcessFrame_Hide(); break;
    case APPEAR:  _ProcessFrame_Appear(); break;
    case BLADE:   _ProcessFrame_Blade(); break;
    case WAND:    _ProcessFrame_Wand(); break;
    case MOVEIN:  _ProcessFrame_MoveIn(); break;
    case MOVEOUT: _ProcessFrame_MoveOut(); break;
    case ROTATE:  _ProcessFrame_Rotate(); break;
    default: break;
    }

    if (moveState != HIDE && moveState != APPEAR)
        _UpdatePosY();
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XBoss_Wizard::_UpdatePosY() {
    ++offsetCounter;
    const unsigned int phase = offsetCounter % 100;
    const float angle = static_cast<float>(phase) / 100.0f * kTwoPi + kPi;
    pos.y = 87.5f + std::sin(angle) * 4.5f;
}

void XBoss_Wizard::_PlayRotateSound(float _previousAngle,
                                    float _currentAngle) {
    const bool crossedBoundary =
        _previousAngle > _currentAngle ||
        (_previousAngle <= kHalfPi && _currentAngle >= kHalfPi) ||
        (_previousAngle <= kPi && _currentAngle >= kPi) ||
        (_previousAngle <= 4.71238899230957f &&
         _currentAngle >= 4.71238899230957f);
    if (!crossedBoundary)
        return;

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(0x02a7, pos.z, lookAt.z);
}

void XBoss_Wizard::_ProcessFrame_Hide() {
    const float distance = game->FindDistanceToCloserHeroXZ(pos);
    if (!roarSoundPlayed && distance < 300.0f) {
        game->app->GetSoundList()->PlayMono(0x02b3, 1.0f, 0);
        roarSoundPlayed = 1;
    }
    if (distance < 110.0f) {
        localCounter = 0;
        moveState = APPEAR;
    }
}

void XBoss_Wizard::_ProcessFrame_Appear() {
    if (localCounter == 1)
        game->app->GetSoundList()->PlayMono(0x02ab, 1.0f, 0);

    float progress = static_cast<float>(localCounter) / 100.0f;
    if (progress > 1.0f)
        progress = 1.0f;

    D3DVECTOR appearancePos = pos;
    appearancePos.y = std::sin(progress * kHalfPi) * 387.5f - 300.0f;
    _SetPos(appearancePos);

    if (localCounter >= 100)
        _UpdatePosY();
    if (localCounter >= 300) {
        posState = RIGHT;
        localCounter = 0;
        moveState = MOVEIN;
    }
}

void XBoss_Wizard::_ProcessFrame_Blade() {
    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02aa, pos.z, lookAt.z);
        blade->Start(posState == LEFT ? 0 : 4);
        toPos = GetRefPos(CENTER);
    }

    const float desiredYaw = FindDirectionXZ(pos, toPos);
    yaw = MakeAngleCloseTo(yaw, desiredYaw, 0.05f, 0.0f, FLT_MAX);
    blade->ProcessFrame();
    if (blade->GetLiveState() == NON) {
        localCounter = 0;
        moveState = MOVEIN;
    }
}

void XBoss_Wizard::_ProcessFrame_Wand() {
    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02aa, pos.z, lookAt.z);
        wand->Start(posState == LEFT ? 0 : 4);
        toPos = GetRefPos(CENTER);
    }

    const float desiredYaw = FindDirectionXZ(pos, toPos);
    yaw = MakeAngleCloseTo(yaw, desiredYaw, 0.05f, 0.0f, FLT_MAX);
    wand->ProcessFrame();
    if (wand->GetLiveState() == NON) {
        localCounter = 0;
        moveState = MOVEIN;
    }
}

void XBoss_Wizard::_ProcessFrame_MoveIn() {
    if (localCounter == 1) {
        if (posState == LEFT) {
            fromPos = GetRefPos(LEFT);
            toPos = GetRefPos(LEFT_CENTER);
        } else if (posState == RIGHT) {
            fromPos = GetRefPos(RIGHT);
            toPos = GetRefPos(RIGHT_CENTER);
        }
    }

    const float progress = static_cast<float>(localCounter) / 150.0f;
    const D3DVECTOR previousPos = pos;
    _SetPos(D3DVectorInterpolate(fromPos, toPos, progress));
    const float movementYaw = FindDirectionXZ(previousPos, pos);
    yaw = MakeAngleCloseTo(yaw, movementYaw, 0.05f, 0.0f, FLT_MAX);

    if (localCounter >= 150) {
        if (posState == LEFT)
            posState = LEFT_CENTER;
        else if (posState == RIGHT)
            posState = RIGHT_CENTER;
        localCounter = 0;
        moveState = ROTATE;
    }
}

void XBoss_Wizard::_ProcessFrame_MoveOut() {
    if (localCounter == 1) {
        if (posState == LEFT_CENTER) {
            fromPos = GetRefPos(LEFT_CENTER);
            toPos = GetRefPos(LEFT);
        } else if (posState == RIGHT_CENTER) {
            fromPos = GetRefPos(RIGHT_CENTER);
            toPos = GetRefPos(RIGHT);
        }
    }

    const float progress = static_cast<float>(localCounter) / 150.0f;
    const D3DVECTOR previousPos = pos;
    _SetPos(D3DVectorInterpolate(fromPos, toPos, progress));
    const float movementYaw = FindDirectionXZ(previousPos, pos);
    yaw = MakeAngleCloseTo(yaw, movementYaw, 0.05f, 0.0f, FLT_MAX);

    if (localCounter >= 150) {
        if (posState == LEFT_CENTER)
            posState = LEFT;
        else if (posState == RIGHT_CENTER)
            posState = RIGHT;
        localCounter = 0;
        moveState = Random(2) == 0 ? WAND : BLADE;
    }
}

void XBoss_Wizard::_ProcessFrame_Rotate() {
    if (localCounter == 1) {
        if (posState == LEFT_CENTER)
            rotateAngle = kPi;
        else if (posState == RIGHT_CENTER)
            rotateAngle = 0.0f;

        toPos = GetRefPos(CENTER);
        rotateRadius = 100.0f;
        rotateSpeed = 1.2f;
        subLocalCounter = 0;
        rotateState = GET_FASTER;
    }

    ++subLocalCounter;
    if (rotateState != STOP) {
        const float previousAngle = rotateAngle;
        rotateAngle = NormaliseAngle(
            rotateAngle + kDegreesToRadians * rotateSpeed);
        if (localCounter > 10)
            _PlayRotateSound(previousAngle, rotateAngle);

        D3DVECTOR orbitPos = toPos;
        orbitPos.x += std::sin(rotateAngle) * rotateRadius;
        orbitPos.z += std::cos(rotateAngle) * rotateRadius;
        _SetPos(orbitPos);
        yaw = FindDirectionXZ(pos, toPos);

        switch (rotateState) {
        case GET_FASTER:
            rotateSpeed += 0.016f;
            if (rotateSpeed > 6.0f)
                rotateSpeed = 6.0f;
            if (rotateSpeed >= 6.0f) {
                subLocalCounter = 0;
                rotateState = GET_CLOSER;
            }
            break;
        case GET_CLOSER:
            rotateRadius -= 0.2f;
            if (rotateRadius < 40.0f)
                rotateRadius = 40.0f;
            if (rotateRadius <= 40.0f) {
                subLocalCounter = 0;
                rotateState = STAY;
            }
            break;
        case STAY:
            if (subLocalCounter >= 300) {
                subLocalCounter = 0;
                rotateState = GET_FURTHER;
            }
            break;
        case GET_FURTHER:
            rotateRadius += 0.2f;
            if (rotateRadius > 100.0f)
                rotateRadius = 100.0f;
            if (rotateRadius >= 100.0f) {
                subLocalCounter = 0;
                rotateState = GET_SLOWER;
            }
            break;
        case GET_SLOWER:
            rotateSpeed -= 0.016f;
            if (rotateSpeed < 1.2f)
                rotateSpeed = 1.2f;
            if (rotateSpeed <= 1.2f) {
                subLocalCounter = 0;
                rotateState = STOP;
            }
            break;
        default:
            break;
        }
        return;
    }

    rotateAngle += kDegreesToRadians * rotateSpeed;
    const float targetAngle =
        posState == LEFT_CENTER ? kTwoPi : 9.42477798461914f;
    if (rotateAngle > targetAngle)
        rotateAngle = targetAngle;

    D3DVECTOR orbitPos = toPos;
    orbitPos.x += std::sin(rotateAngle) * rotateRadius;
    orbitPos.z += std::cos(rotateAngle) * rotateRadius;
    _SetPos(orbitPos);
    yaw = FindDirectionXZ(pos, toPos);

    if (rotateAngle >= targetAngle) {
        posState = posState == LEFT_CENTER ? RIGHT_CENTER : LEFT_CENTER;
        localCounter = 0;
        moveState = MOVEOUT;
    }
}

D3DVECTOR XBoss_Wizard::GetRefPos(POSSTATE _state) {
    D3DVECTOR referencePos = MakeD3DVector(100.0f, 87.5f, startPos.z);
    switch (_state) {
    case LEFT:        referencePos.z -= 200.0f; break;
    case RIGHT:       referencePos.z += 200.0f; break;
    case LEFT_CENTER: referencePos.z -= 100.0f; break;
    case RIGHT_CENTER:referencePos.z += 100.0f; break;
    case UP_CENTER:   referencePos.x -= 100.0f; break;
    case DOWN_CENTER: referencePos.x += 100.0f; break;
    default: break;
    }
    return referencePos;
}

XBoss_WizardBlade::XBoss_WizardBlade(XGameObject* _game,
                                     XBoss_Wizard* _parent)
    : XBossBase(_game, _parent->GetPos()),
      windDir(-1),
      parent(_parent),
      moveState(NON),
      rotateSpeed(0.0f) {
    model = new JObject3DX(_game->app->GetModelList(), 0x029c);
}

XBoss_WizardBlade::~XBoss_WizardBlade() = default;

void XBoss_WizardBlade::ProcessFrame() {
    XBossBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case APPEAR:        _ProcessFrame_Appear(); break;
    case ROTATE_FASTER: _ProcessFrame_RotateFaster(); break;
    case ROTATE_STABLE: _ProcessFrame_RotateStable(); break;
    case ROTATE_SLOWER: _ProcessFrame_RotateSlower(); break;
    case DISAPPEAR:     _ProcessFrame_Disappear(); break;
    default: break;
    }
    _UpdatePosAndYaw();
    _PushHero(game->heroA);
    _PushHero(game->heroB);
    _UpdateWorldMatrix();
}

void XBoss_WizardBlade::Start(int _windDir) {
    windDir = _windDir;
    scale = 0.0f;
    rotateSpeed = 0.0f;
    _UpdatePosAndYaw();
    _UpdateWorldMatrix();
    localCounter = 0;
    liveState = NORMAL;
    moveState = APPEAR;
}

void XBoss_WizardBlade::_UpdatePosAndYaw() {
    yaw = parent->yaw;
    pos = parent->pos;
    pos.x += std::sin(yaw) * 38.0f;
    pos.z += std::cos(yaw) * 38.0f;
}

void XBoss_WizardBlade::_PushHero(XHeroBase* _hero) {
    if (liveState != NORMAL || _hero->GetLiveState() != XHeroBase::NORMAL)
        return;
    if (moveState == NON || moveState == APPEAR || moveState == DISAPPEAR)
        return;

    const float push = rotateSpeed / 10.0f * 1.375f;
    if (windDir == 0) {
        _hero->IncreasePushZ(push);
    } else if (windDir == 4) {
        const float reversePush = -push;
        _hero->IncreasePushZ(reversePush);
    }
}

void XBoss_WizardBlade::_ProcessFrame_Appear() {
    const float progress = static_cast<float>(localCounter) / 120.0f;
    scale = std::sin(progress * kHalfPi);
    if (localCounter >= 120) {
        localCounter = 0;
        moveState = ROTATE_FASTER;
    }
}

void XBoss_WizardBlade::_ProcessFrame_RotateFaster() {
    if (localCounter == 1)
        rotateSpeed = 0.0f;
    rotateSpeed += 0.02f;
    if (rotateSpeed > 10.0f)
        rotateSpeed = 10.0f;

    roll = NormaliseAngle(roll - kDegreesToRadians * rotateSpeed);
    if (rotateSpeed >= 10.0f) {
        localCounter = 0;
        moveState = ROTATE_STABLE;
    }
}

void XBoss_WizardBlade::_ProcessFrame_RotateStable() {
    roll = NormaliseAngle(roll - 0.1745329201221466f);
    if (localCounter >= 800) {
        localCounter = 0;
        moveState = ROTATE_SLOWER;
    }
}

void XBoss_WizardBlade::_ProcessFrame_RotateSlower() {
    if (localCounter == 1)
        rotateSpeed = 10.0f;
    rotateSpeed -= 0.02f;
    if (rotateSpeed < 0.0f)
        rotateSpeed = 0.0f;
    roll = NormaliseAngle(roll - kDegreesToRadians * rotateSpeed);

    if (rotateSpeed <= 0.0f) {
        localCounter = 0;
        moveState = DISAPPEAR;
    }
}

void XBoss_WizardBlade::_ProcessFrame_Disappear() {
    const float progress = static_cast<float>(localCounter) / 40.0f;
    scale = std::cos(progress * kHalfPi);
    if (localCounter >= 40) {
        localCounter = 0;
        moveState = NON;
        liveState = XBossBase::NON;
    }
}

XBoss_WizardWand::XBoss_WizardWand(XGameObject* _game,
                                   XBoss_Wizard* _parent)
    : XBossBase(_game, _parent->GetPos()),
      parent(_parent),
      moveState(NON),
      wandDir(-1),
      fireTimer(0) {
    model = new JObject3DX(_game->app->GetModelList(), 0x029b);
}

XBoss_WizardWand::~XBoss_WizardWand() = default;

void XBoss_WizardWand::ProcessFrame() {
    XBossBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case APPEAR:     _ProcessFrame_Appear(); break;
    case STICK_OUT:  _ProcessFrame_StickOut(); break;
    case STICK_IN:   _ProcessFrame_StickIn(); break;
    case ATTACK:     _ProcessFrame_Attack(); break;
    case DISAPPEAR:  _ProcessFrame_Disappear(); break;
    default: break;
    }
    _UpdatePosAndYaw();
    _UpdateWorldMatrix();
}

void XBoss_WizardWand::Start(int _wandDir) {
    wandDir = _wandDir;
    scale = 0.0f;
    pitch = 0.0f;
    _UpdatePosAndYaw();
    _UpdateWorldMatrix();
    fireTimer = 120;
    localCounter = 0;
    liveState = NORMAL;
    moveState = APPEAR;
}

D3DVECTOR XBoss_WizardWand::GetFirePos() const {
    D3DVECTOR firePos = pos;
    firePos.x += std::sin(yaw) * 50.0f;
    firePos.y -= 20.0f;
    firePos.z += std::cos(yaw) * 50.0f;
    return firePos;
}

void XBoss_WizardWand::_UpdatePosAndYaw() {
    yaw = parent->yaw;
    pos = parent->pos;
    pos.x += std::sin(yaw);
    pos.z += std::cos(yaw);
}

void XBoss_WizardWand::_ProcessFrame_Appear() {
    scale = std::sin(static_cast<float>(localCounter) / 100.0f * kHalfPi);
    if (localCounter >= 100) {
        localCounter = 0;
        moveState = STICK_OUT;
    }
}

void XBoss_WizardWand::_ProcessFrame_StickOut() {
    const float progress = static_cast<float>(localCounter) / 50.0f;
    pitch = std::sin(progress * kHalfPi) * 1.0471975803375244f;
    if (localCounter >= 50) {
        pitch = 1.0471975803375244f;
        localCounter = 0;
        moveState = ATTACK;
    }
}

void XBoss_WizardWand::_ProcessFrame_StickIn() {
    const float progress = static_cast<float>(localCounter) / 50.0f;
    pitch = (1.0f - std::sin(progress * kHalfPi)) *
            1.0471975803375244f;
    if (localCounter >= 50) {
        pitch = 0.0f;
        localCounter = 0;
        moveState = DISAPPEAR;
    }
}

void XBoss_WizardWand::_ProcessFrame_Attack() {
    constexpr unsigned int kAttackDuration = 2000;

    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a9, pos.z, lookAt.z);
    }

    if (localCounter % 4 == 1)
        game->particleList->CreateWizardFireFlash(GetFirePos());

    --fireTimer;
    if (fireTimer <= 0) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x02a8, pos.z, lookAt.z);
        game->bulletList->CreateWizardFire(GetFirePos(), yaw);
        if (localCounter < 666)
            fireTimer = 160;
        else if (localCounter < 1332)
            fireTimer = 130;
        else
            fireTimer = 105;
    }

    if (localCounter >= kAttackDuration) {
        localCounter = 0;
        moveState = STICK_IN;
    }
}

void XBoss_WizardWand::_ProcessFrame_Disappear() {
    const float progress = static_cast<float>(localCounter) / 40.0f;
    scale = std::cos(progress * kHalfPi);
    if (localCounter >= 40) {
        localCounter = 0;
        moveState = NON;
        liveState = XBossBase::NON;
    }
}
