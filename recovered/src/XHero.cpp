#include "recovered_enemy.hpp"

#include "recovered_map.hpp"
#include "recovered_object3d.hpp"
#include "recovered_platform.hpp"
#include "recovered_services.hpp"
#include "recovered_settings.hpp"
#include "recovered_standard.hpp"

#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadiansPerDegree = 0.01745329238f;
constexpr float kWalkMinimum = 0.5f;
constexpr float kWalkMaximum = 0.9f;
constexpr float kWalkRange = 0.4f;
constexpr float kWalkSpeed = 1.2f;
constexpr float kGravity = 0.08f;
constexpr int kDamageDuration = 400;
constexpr int kDamageFlashPeriod = 12;
constexpr float kMaximumFallSpeed = -4.0f;
constexpr float kJumpSpeed = 3.5f;
constexpr float kWaterSurface = -38.0f;
constexpr float kWaterDeathY = -58.0f;
constexpr float kFallDeathY = -200.0f;
constexpr float kWarpCompleteY = 320.0f;
constexpr float kGoalRadius = 20.0f;
constexpr float kMoveTurnWeight = 0.15f;
constexpr float kMoveTurnLimit = 0.052359879f;
constexpr float kKnockBackDecay = 0.06f;
constexpr float kJumpPitch = 0.13962634f;
constexpr float kFallPitch = -0.27925268f;

void PlayHeroSound(XGameObject* game, const D3DVECTOR& position, WORD soundId) {
    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(soundId, position.z, lookAt.z);
}

} // namespace

XHeroBase::XHeroBase(XGameObject* _game)
    : beingPushedByFloorFan(0), game(_game), liveState(NON), jumpState(LAND),
      localCounter(0), walkCounter(0), startPos{0.0f, 0.0f, 0.0f},
      pos{0.0f, 0.0f, 0.0f}, yaw(0.0f), pitch(0.0f), wandOut(0), heroAbove(0),
      beingKnockBack(0), knockBackDir(0.0f), knockBackSpeed(0.0f),
      push{0.0f, 0.0f, 0.0f}, verticalSpeed(0.0f), warpRotSpeed(0.0f),
      mpRecoveryCounter(0), mpRecoveryFrames(0), damageCounter(0),
      bodyModel(nullptr),
      wandModel(new JObject3DX(_game->app->GetModelList(), 0x1b7)),
      shadow(new XShadow(_game, 35.0f)),
      collideBox(new XCollideBox(_game->app, 26.0f, 29.0f)), input{} {
    constexpr WORD wandFrames[] = {0x1b8, 0x1bf, 0x1c3, 0x1c1, 0x1c2, 0x1bd,
                                   0x1be, 0x1c4, 0x1c5, 0x1c6, 0x1c7};
    for (WORD frame : wandFrames) wandModel->AppendFrame(frame);
}

XHeroBase::~XHeroBase() {
    delete bodyModel;
    delete wandModel;
    delete shadow;
    delete collideBox;
    bodyModel = nullptr;
    wandModel = nullptr;
    shadow = nullptr;
    collideBox = nullptr;
}

const JObject3DX& XHeroBase::GetModel() const { return *bodyModel; }
const D3DVECTOR& XHeroBase::GetPos() const { return pos; }

D3DVECTOR XHeroBase::GetCenterPos() const {
    D3DVECTOR center = pos;
    center.y += 14.5f;
    return center;
}

const XCollideBox& XHeroBase::GetCollideBox() const { return *collideBox; }
float XHeroBase::GetYaw() const { return yaw; }
XHeroBase::LIVESTATE XHeroBase::GetLiveState() const { return liveState; }
XHeroBase::JUMPSTATE XHeroBase::GetJumpState() const { return jumpState; }

void XHeroBase::UpdateMagicLevel() {
    static constexpr int recoveryFrames[8] = {80, 70, 60, 50, 40, 32, 24, 16};
    XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    int level = status.magicLevel;
    if (level < 0) level = status.magicLevel = 0;
    if (level > 7) level = status.magicLevel = 7;
    mpRecoveryFrames = recoveryFrames[level];
}

int XHeroBase::BeingDamage() const { return damageCounter > 0; }
int XHeroBase::HeroAbove() const { return heroAbove; }

int XHeroBase::CollisionCheck(const D3DVECTOR& position) const {
    return liveState == NORMAL ? collideBox->CollisionCheck(position) : 0;
}

int XHeroBase::CollisionCheckX(float& desiredX,
                               const XCollideBox& otherBox) const {
    return liveState == NORMAL
               ? collideBox->CollisionCheckX(desiredX, otherBox, 0)
               : 0;
}

int XHeroBase::CollisionCheckZ(float& desiredZ,
                               const XCollideBox& otherBox) const {
    return liveState == NORMAL
               ? collideBox->CollisionCheckZ(desiredZ, otherBox, 0)
               : 0;
}

int XHeroBase::CollisionCheckY(float& desiredY,
                               const XCollideBox& otherBox) const {
    return liveState == NORMAL
               ? collideBox->CollisionCheckY(desiredY, otherBox)
               : 0;
}

void XHeroBase::SetStartPos(const D3DVECTOR& position) { startPos = position; }

void XHeroBase::SetPos(const D3DVECTOR& position) {
    pos = position;
    collideBox->SetPos(pos);
}

void XHeroBase::SetPosX(const float& x) {
    pos.x = x;
    collideBox->SetPosX(pos.x);
}

void XHeroBase::SetPosZ(const float& z) {
    pos.z = z;
    collideBox->SetPosZ(pos.z);
}

void XHeroBase::SetPosY(const float& y) {
    pos.y = y;
    collideBox->SetPosY(pos.y);
}

void XHeroBase::SetHeroAbove(int value) { heroAbove = value; }

void XHeroBase::IncreaseLife() {
    XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    if (++status.life > 5) status.life = 5;
}

void XHeroBase::IncreaseGold(int amount) {
    XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    int gold = status.gold + amount;
    if (gold > 9999) gold = 9999;
    status.gold = static_cast<short>(gold);
}

void XHeroBase::DecreaseGold(int amount) {
    XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    int gold = status.gold - amount;
    if (gold < 0) gold = 0;
    status.gold = static_cast<short>(gold);
}

void XHeroBase::IncreasePushX(const float& amount) { push.x += amount; }
void XHeroBase::IncreasePushZ(const float& amount) { push.z += amount; }
void XHeroBase::IncreasePushY(const float& amount) { push.y += amount; }

void XHeroBase::Damage() {
    if (damageCounter > 0) return;
    PlayHeroSound(game, pos, 0x263);
    XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    --status.life;
    damageCounter = kDamageDuration;
    bodyModel->UseWhiteMaterial(1);
    wandModel->UseWhiteMaterial(1);
    if (status.life <= 0) {
        localCounter = 0;
        jumpState = LAND;
        liveState = DYING;
    }
}

void XHeroBase::StartDying() {
    localCounter = 0;
    jumpState = LAND;
    liveState = DYING;
}

void XHeroBase::KnockBack(const D3DVECTOR& causePos) {
    knockBackSpeed = beingKnockBack ? 1.6f : 2.4f;
    knockBackDir = FindDirectionXZ(causePos, pos);
    beingKnockBack = 1;
}

void XHeroBase::Reset() {
    UpdateMagicLevel();
    SetPos(startPos);
    SetPosY(800.0f);
    yaw = 0.0f;
    pitch = 0.0f;
    _UpdateWorldMatrix();
    wandOut = 0;
    heroAbove = 0;
    beingKnockBack = 0;
    knockBackDir = knockBackSpeed = 0.0f;
    push = MakeD3DVector(0.0f, 0.0f, 0.0f);
    verticalSpeed = warpRotSpeed = 0.0f;
    wandModel->SetCurrentFrame(0);
    const XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    wandModel->SetCurrentFrame(static_cast<int>(status.wandType) * 2);
    beingPushedByFloorFan = 0;
    mpRecoveryCounter = 0;
    damageCounter = 0;
    bodyModel->UseWhiteMaterial(0);
    wandModel->UseWhiteMaterial(0);
    walkCounter = 0;
    localCounter = 0;
    jumpState = LAND;
    liveState = NORMAL;
}

void XHeroBase::Render() {
    if (liveState == NON || liveState == DEAD || liveState == COMPLETED) return;

    if (jumpState == JUMP) {
        bodyModel->SetCurrentFrame(4);
    } else if (jumpState == FALL) {
        bodyModel->SetCurrentFrame(5);
    } else if (walkCounter == 0) {
        bodyModel->SetCurrentFrame(0);
    } else {
        bodyModel->SetCurrentFrame(static_cast<int>(((walkCounter - 1) / 9 + 1) % 4));
    }

    const XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
    wandModel->SetCurrentFrame(static_cast<int>(status.wandType) * 2 +
                               (wandOut ? 1 : 0));
    bodyModel->Render();
    wandModel->Render();
    shadow->SetPos(pos);
    shadow->Render();
    collideBox->Render();
}

void XHeroBase::_UpdateWorldMatrix() {
    bodyModel->SetPitch(pitch);
    bodyModel->SetYaw(yaw);
    bodyModel->SetPos(pos);
    bodyModel->UpdateWorldMatrix();
    wandModel->SetPitch(pitch);
    wandModel->SetYaw(yaw);
    wandModel->SetPos(pos);
    wandModel->UpdateWorldMatrix();
}

int XHeroBase::_GetKeyDir() const {
    if (!input.keyRight && !input.keyLeft && !input.keyUp && !input.keyDown)
        return -1;
    if (input.keyRight) {
        if (input.keyUp) return 7;
        if (input.keyDown) return 1;
        return 0;
    }
    if (input.keyLeft) {
        if (input.keyUp) return 5;
        if (input.keyDown) return 3;
        return 4;
    }
    if (input.keyUp) return 6;
    return 2;
}

void XHeroBase::ProcessFrame(XHeroBase& otherHero) {
    if (liveState == NON || liveState == DEAD || liveState == COMPLETED) return;
    ++localCounter;

    if (damageCounter > 0) {
        --damageCounter;
        if (damageCounter == 0) {
            bodyModel->UseWhiteMaterial(0);
            wandModel->UseWhiteMaterial(0);
        } else {
            const int elapsed = kDamageDuration - damageCounter;
            const int flash = (elapsed / kDamageFlashPeriod) % 2 == 0;
            bodyModel->UseWhiteMaterial(flash);
            wandModel->UseWhiteMaterial(flash);
        }
    }

    if (liveState == NORMAL) {
        const D3DVECTOR oldPos = pos;
        pos.x += push.x;
        pos.y += push.y;
        pos.z += push.z;
        push = MakeD3DVector(0.0f, 0.0f, 0.0f);

        if (beingKnockBack) {
            pos.x += std::sin(knockBackDir) * knockBackSpeed;
            pos.z += std::cos(knockBackDir) * knockBackSpeed;
            yaw = MakeAngleCloseTo(yaw, knockBackDir + kPi, 0.1f, 0.0f,
                                   3.402823466e38f);
            knockBackSpeed -= kKnockBackDecay;
            if (knockBackSpeed <= 0.0f) beingKnockBack = 0;
        }

        _UpdateInput();
        float desiredYaw = yaw;
        float movement = 0.0f;
        if (knockBackSpeed < 1.0f) {
            if (input.keyControlUsed) {
                movement = kWalkMaximum;
                desiredYaw = static_cast<float>(_GetKeyDir()) * (kPi / 4.0f);
            } else {
                movement = std::sqrt(input.valueX * input.valueX +
                                     input.valueY * input.valueY);
                if (movement > kWalkMaximum) movement = kWalkMaximum;
                desiredYaw = FindYaw(input.valueY, input.valueX);
            }
        }

        if (movement < kWalkMinimum) {
            walkCounter = 0;
        } else {
            yaw = MakeAngleCloseTo(yaw, desiredYaw, kMoveTurnWeight,
                                   kMoveTurnLimit, 3.402823466e38f);
            const float speed = kWalkSpeed *
                (((movement - kWalkMinimum) / kWalkRange) * 0.8f + 0.2f);
            pos.x += speed * std::sin(desiredYaw);
            pos.z += speed * std::cos(desiredYaw);
            ++walkCounter;
        }

        verticalSpeed -= kGravity;
        if (verticalSpeed < kMaximumFallSpeed)
            verticalSpeed = kMaximumFallSpeed;

        float desiredX = pos.x;
        otherHero.CollisionCheckX(desiredX, *collideBox);
        game->staticObjList->CollisionCheckX(desiredX, *collideBox, 0);
        game->candleList->CollisionCheckX(desiredX, *collideBox, 0);
        game->platformList->CollisionCheckX(desiredX, *collideBox, 0);
        game->map->CollisionCheckX(desiredX, *collideBox);
        SetPosX(desiredX);

        float desiredZ = pos.z;
        otherHero.CollisionCheckZ(desiredZ, *collideBox);
        game->staticObjList->CollisionCheckZ(desiredZ, *collideBox, 0);
        game->candleList->CollisionCheckZ(desiredZ, *collideBox, 0);
        game->platformList->CollisionCheckZ(desiredZ, *collideBox, 0);
        game->map->CollisionCheckZ(desiredZ, *collideBox);
        SetPosZ(desiredZ);

        if (heroAbove) {
            otherHero.IncreasePushX(pos.x - oldPos.x);
            otherHero.IncreasePushZ(pos.z - oldPos.z);
        }

        int verticalCollision = 0;
        float desiredY = pos.y + verticalSpeed;
        if (verticalSpeed < 0.0f) {
            const int hitHero = otherHero.CollisionCheckY(desiredY, *collideBox);
            const int standOnHero = hitHero && !beingPushedByFloorFan;
            const int hitStatic = game->staticObjList->CollisionCheckY(
                desiredY, *collideBox);
            const int hitPlatform = game->platformList->CollisionCheckY(
                desiredY, *collideBox);
            const int hitMap = game->map->CollisionCheckY(desiredY, *collideBox);
            const int hitCandle = game->candleList->CollisionCheckY(
                desiredY, *collideBox);
            verticalCollision = standOnHero || hitStatic || hitPlatform ||
                                hitMap || hitCandle;
            otherHero.SetHeroAbove(standOnHero);
            if (hitPlatform) {
                XPlatformBase* platform = game->platformList->GetLastCollidePlatform();
                if (IsHeroA()) platform->SetHeroAAbove(1);
                else platform->SetHeroBAbove(1);
            }
        } else {
            const int hitHero = otherHero.CollisionCheckY(desiredY, *collideBox);
            const int hitStatic = game->staticObjList->CollisionCheckY(
                desiredY, *collideBox);
            const int hitCandle = game->candleList->CollisionCheckY(
                desiredY, *collideBox);
            verticalCollision = hitHero || hitStatic || hitCandle;
            otherHero.SetHeroAbove(0);
        }
        SetPosY(desiredY);

        XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
        if (input.button1Pressed && !wandOut && status.magicPoint > 0) {
            PlayHeroSound(game, pos, IsHeroA() ? 0x269 : 0x26a);
            --status.magicPoint;
            mpRecoveryCounter = 0;
            game->heroFireList->CreateFire(this);
        }
        wandOut = input.button1Down;
        ++mpRecoveryCounter;
        if (mpRecoveryCounter > mpRecoveryFrames) {
            mpRecoveryCounter = 0;
            if (++status.magicPoint > 10) status.magicPoint = 10;
        }

        if (jumpState == LAND) {
            pitch = MakeAngleCloseTo(pitch, 0.0f, 0.2f, 0.0f,
                                     3.402823466e38f);
            if (verticalCollision) {
                verticalSpeed = 0.0f;
                if (input.button2Pressed) {
                    PlayHeroSound(game, pos, 0x266);
                    verticalSpeed = kJumpSpeed;
                    jumpState = JUMP;
                }
            } else {
                jumpState = FALL;
            }
        } else if (jumpState == JUMP) {
            pitch = MakeAngleCloseTo(pitch, kJumpPitch, 0.1f, 0.0f,
                                     3.402823466e38f);
            if (verticalCollision) {
                if (verticalSpeed > 0.0f) verticalSpeed = 0.0f;
                jumpState = FALL;
            } else if (verticalSpeed <= 0.0f) {
                jumpState = FALL;
            }
        } else {
            pitch = MakeAngleCloseTo(pitch, kFallPitch, 0.1f, 0.0f,
                                     3.402823466e38f);
            if (verticalCollision) {
                if (verticalSpeed <= kMaximumFallSpeed) {
                    PlayHeroSound(game, pos, 0x2ad);
                    D3DVECTOR landPos = pos;
                    landPos.y += 0.5f;
                    game->particleList->CreateLandEffect(landPos);
                }
                verticalSpeed = 0.0f;
                jumpState = LAND;
            }
        }

        _UpdateWorldMatrix();
        if (!game->map->UseWater() && pos.y < kFallDeathY) {
            jumpState = LAND;
            liveState = DYING;
            return;
        }
        if (game->map->UseWater() && pos.y < kWaterDeathY) {
            D3DVECTOR wavePos = pos;
            wavePos.y = kWaterSurface;
            game->particleList->CreateWaterWave(wavePos, 1, 1);
            jumpState = LAND;
            liveState = DYING;
            return;
        }
        if (game->map->ReadyForWarp() &&
            ApproxDistance(pos, game->map->GetGoalPos()) < kGoalRadius) {
            game->map->CloseWarpZone();
            localCounter = 0;
            jumpState = LAND;
            liveState = WARP;
            return;
        }
        beingPushedByFloorFan = 0;
        return;
    }

    if (liveState == WARP) {
        if (localCounter == 1) {
            PlayHeroSound(game, pos, 0x272);
            verticalSpeed = 0.8f;
            warpRotSpeed = 8.0f;
            jumpState = FALL;
        }
        pitch = MakeAngleCloseTo(pitch, -0.17453292f, 0.05f, 0.0f,
                                 3.402823466e38f);
        yaw = NormaliseAngle(yaw - warpRotSpeed * kRadiansPerDegree);
        SetPosY(pos.y + verticalSpeed);
        _UpdateWorldMatrix();
        if (localCounter % 25 == 1)
            game->particleList->CreateHeroWarpPhoton(IsHeroA());
        if (pos.y > kWarpCompleteY) {
            localCounter = 0;
            liveState = COMPLETED;
        }
        return;
    }

    if (liveState == DYING) {
        if (localCounter == 1) {
            PlayHeroSound(game, pos, 0x27e);
            pitch = 0.0f;
            verticalSpeed = 5.0f;
        }
        SetPosY(pos.y + verticalSpeed);
        yaw = NormaliseAngle(yaw + 0.2443461f);
        verticalSpeed -= kGravity;
        if (verticalSpeed < -3.0f) {
            game->particleList->CreateEnemyExplode(GetCenterPos(), 1);
            game->heroFireList->Create8Way(this);
            PlayHeroSound(game, pos, 0x26e);

            XHeroStatus& status = game->app->GetHeroStatus(IsHeroA());
            int minimumLoss = 0;
            if (game->boss == nullptr)
                minimumLoss = 3 * (5 - static_cast<int>(status.life));
            int lostGold = status.gold;
            if (status.gold > minimumLoss) {
                const int variableLoss = static_cast<int>(
                    (status.gold - minimumLoss) * 0.1f);
                lostGold = minimumLoss + variableLoss;
            }
            DecreaseGold(lostGold);
            game->app->GetStatusDisplay()->ShowLostGoldMessage(IsHeroA(),
                                                                lostGold);
            status.life = 5;
            status.magicPoint = 10;
            localCounter = 0;
            liveState = DEAD;
            return;
        }
        _UpdateWorldMatrix();
    }
}

XHeroA::XHeroA(XGameObject* _game) : XHeroBase(_game) {
    bodyModel = new JObject3DX(_game->app->GetModelList(), 0x163);
    constexpr WORD frames[] = {0x164, 0x163, 0x165, 0x167, 0x166};
    for (WORD frame : frames) bodyModel->AppendFrame(frame);
    bodyModel->SetCollisionModel(0x179);
}

XHeroA::~XHeroA() = default;
int XHeroA::IsHeroA() const { return 1; }

void XHeroA::_UpdateInput() {
    JDInput* device = game->app->GetDInput();
    constexpr int player = 0;
    using ::magebros::vulkan::GameAction;
    input.keyRight = device->GetActionState(player, GameAction::Right, false);
    input.keyLeft = device->GetActionState(player, GameAction::Left, false);
    input.keyUp = device->GetActionState(player, GameAction::Up, false);
    input.keyDown = device->GetActionState(player, GameAction::Down, false);
    input.button1Pressed = device->GetActionPressed(player, GameAction::Fire);
    input.button1Down = device->GetActionState(player, GameAction::Fire);
    input.button2Pressed = device->GetActionPressed(player, GameAction::Jump);
    input.button2Down = device->GetActionState(player, GameAction::Jump);

    input.keyControlUsed = input.keyRight || input.keyLeft || input.keyUp ||
                           input.keyDown;
    if (!input.keyControlUsed) {
        if (RegInfo_GetDisableJoystick() || !device->UsesStandardDirectionGamepad(player)) {
            input.valueX = input.valueY = 0.0f;
        } else {
            input.valueX = device->GetJoyDirValueX(player);
            input.valueY = device->GetJoyDirValueY(player);
        }
    }
}

XHeroB::XHeroB(XGameObject* _game) : XHeroBase(_game) {
    bodyModel = new JObject3DX(_game->app->GetModelList(), 0x168);
    constexpr WORD frames[] = {0x169, 0x168, 0x16a, 0x16c, 0x16b};
    for (WORD frame : frames) bodyModel->AppendFrame(frame);
    bodyModel->SetCollisionModel(0x179);
}

XHeroB::~XHeroB() = default;
int XHeroB::IsHeroA() const { return 0; }

void XHeroB::_UpdateInput() {
    JDInput* device = game->app->GetDInput();
    constexpr int player = 1;
    using ::magebros::vulkan::GameAction;
    input.keyRight = device->GetActionState(player, GameAction::Right, false);
    input.keyLeft = device->GetActionState(player, GameAction::Left, false);
    input.keyUp = device->GetActionState(player, GameAction::Up, false);
    input.keyDown = device->GetActionState(player, GameAction::Down, false);
    input.button1Pressed = device->GetActionPressed(player, GameAction::Fire);
    input.button1Down = device->GetActionState(player, GameAction::Fire);
    input.button2Pressed = device->GetActionPressed(player, GameAction::Jump);
    input.button2Down = device->GetActionState(player, GameAction::Jump);

    input.keyControlUsed = input.keyRight || input.keyLeft || input.keyUp ||
                           input.keyDown;
    if (!input.keyControlUsed) {
        if (RegInfo_GetDisableJoystick() || !device->UsesStandardDirectionGamepad(player)) {
            input.valueX = input.valueY = 0.0f;
        } else {
            input.valueX = device->GetJoyDirValueX(player);
            input.valueY = device->GetJoyDirValueY(player);
        }
    }
}
