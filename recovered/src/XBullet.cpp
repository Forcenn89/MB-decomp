#include "recovered_bullet.hpp"

#include "recovered_map.hpp"
#include "recovered_object3d.hpp"
#include "recovered_platform.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr int kBulletSlots = 50;
constexpr float kPiOverFour = 0.7853981634f;
constexpr float kQuarterTurn = 1.5707963268f;
constexpr float kOne = 1.0f;
constexpr float kHalf = 0.5f;
constexpr float kCannonSpinRate = 0.0698131701f;
constexpr float kCannonSpeed = 1.4f;
constexpr float kRBallGravity = 0.016f;
constexpr float kRBallSpinRate = 0.0610865243f;
constexpr float kNeedleGravity = 0.04f;
constexpr float kFalloutY = -200.0f;
constexpr float kWaterY = -38.0f;
constexpr float kWaterBottomY = -43.0f;
constexpr float kWaterWaveY = -38.0f;
constexpr float kBulletImpactRadius = 9.0f;
constexpr float kRocketMoveSpeed = 0.085f;
constexpr unsigned int kRocketMoveFrames = 500;
constexpr float kRocketMoveTurnRate = 0.0226893f;
constexpr float kRocketTurnRate = 0.01309f;
constexpr float kRocketPitchRate = 0.0174532924f;
constexpr float kRocketLaunchSpeed = 3.0f;
constexpr WORD kRocketLaunchSound = 0x262;
constexpr float kWizardYawRate = 0.020944f;
constexpr float kWizardPitchRate = 0.0139626f;
constexpr float kWizardAcceleration = 0.008f;
constexpr float kWizardMaxSpeed = 3.0f;
constexpr float kWizardScaleStep = 0.015f;
constexpr float kWizardMaxScale = 1.0f;
constexpr float kFlameInitialSpeed = 4.5f;
constexpr float kFlameDeceleration = 0.03f;
constexpr unsigned int kFlameFalloutFrames = 64;

void CreateWaterImpact(XGameObject* game, const D3DVECTOR& position) {
    if (position.y > kWaterBottomY) {
        D3DVECTOR wavePosition = position;
        wavePosition.y = kWaterWaveY;
        game->particleList->CreateWaterWave(wavePosition, 0, 1);
    }
    game->particleList->CreateBulletExplode(position);
}

int CollidesWithWorld(XGameObject* game, const D3DVECTOR& position) {
    return game->map->IsBlockedFloat(position.x, position.z, position.y) ||
           game->staticObjList->CollisionCheck(position) ||
           game->platformList->CollisionCheck(position);
}

} // namespace

XBulletList::XBulletList(XGameObject* _game) : game(_game), array{} {}

XBulletList::~XBulletList() { Empty(); }

void XBulletList::CreateCannonBall(const D3DVECTOR& position, int direction) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_Cannon(game, position,
                                                        direction);
}

void XBulletList::CreateCannonRBall(const D3DVECTOR& position,
                                    float direction) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_CannonRBall(
            game, position, direction);
}

void XBulletList::CreateNeedleBall(const D3DVECTOR& position,
                                   float direction) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_NeedleBall(
            game, position, direction);
}

void XBulletList::CreateRocket(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_Rocket(game, position);
}

void XBulletList::CreateFlame(const D3DVECTOR& position, float dirYaw,
                              float dirPitch) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_Flame(
            game, position, dirYaw, dirPitch);
}

void XBulletList::CreateWizardFire(const D3DVECTOR& position, float yaw) {
    const int index = GetNullIndex();
    if (index >= 0)
        array[index] = new (std::nothrow) XBullet_WizardFire(
            game, position, yaw);
}

int XBulletList::CollisionCheck_Fire(const XHeroFire& fire) {
    for (XBulletBase* bullet : array) {
        if (bullet != nullptr && bullet->CollisionCheck_Fire(fire))
            return 1;
    }
    return 0;
}

void XBulletList::Empty() {
    for (XBulletBase*& bullet : array) {
        delete bullet;
        bullet = nullptr;
    }
}

void XBulletList::ProcessFrame() {
    for (XBulletBase*& bullet : array) {
        if (bullet == nullptr)
            continue;
        bullet->ProcessFrame();
        if (bullet->GetState() == XBulletBase::NON) {
            delete bullet;
            bullet = nullptr;
        }
    }
}

void XBulletList::Render() {
    for (XBulletBase* bullet : array) {
        if (bullet != nullptr)
            bullet->Render();
    }
}

int XBulletList::GetNullIndex() const {
    for (int i = 0; i < kBulletSlots; ++i) {
        if (array[i] == nullptr)
            return i;
    }
    return -1;
}

XBulletBase::XBulletBase(XGameObject* _game, const D3DVECTOR& _pos)
    : game(_game), liveState(NON), localCounter(0), pos(_pos), yaw(0.0f),
      pitch(0.0f), radius(0.0f), model(nullptr), shadow(nullptr),
      sphere(nullptr) {}

XBulletBase::~XBulletBase() {
    delete model;
    model = nullptr;
    delete shadow;
    shadow = nullptr;
    delete sphere;
    sphere = nullptr;
}

const XBulletBase::LIVESTATE& XBulletBase::GetState() const {
    return liveState;
}

int XBulletBase::CollisionCheck_Fire(const XHeroFire& fire) {
    if (liveState != NORMAL)
        return 0;

    const D3DVECTOR& firePosition = fire.GetPos();
    const float combinedRadius = radius + fire.GetRadius();
    if (std::fabs(pos.z - firePosition.z) > combinedRadius ||
        std::fabs(pos.x - firePosition.x) > combinedRadius)
        return 0;
    return ApproxDistance(pos, firePosition) < combinedRadius;
}

void XBulletBase::Render() {
    if (liveState == NON)
        return;
    if (model != nullptr)
        model->Render();
    if (shadow != nullptr) {
        shadow->SetPos(pos);
        shadow->Render();
    }
    if (sphere != nullptr) {
        sphere->SetPos(pos);
        sphere->Render();
    }
}

void XBulletBase::ProcessFrame() { ++localCounter; }

int XBulletBase::_CollisionCheck_Hero(XHeroBase& hero) {
    if (liveState != NORMAL || hero.GetLiveState() != XHeroBase::NORMAL)
        return 0;

    const D3DVECTOR& heroPosition = hero.GetPos();
    const XCollideBox& heroBox = hero.GetCollideBox();
    if (std::fabs(pos.z - heroPosition.z) > radius + heroBox.WidthZ() ||
        std::fabs(pos.x - heroPosition.x) > radius + heroBox.WidthX())
        return 0;
    if (!hero.GetModel().CheckCollision_Sphere(pos, radius))
        return 0;

    hero.Damage();
    hero.KnockBack(pos);
    return 1;
}

void XBulletBase::_UpdateWorldMatrix() {
    if (model == nullptr)
        return;
    model->SetYaw(yaw);
    model->SetPitch(pitch);
    model->SetPos(pos);
    model->UpdateWorldMatrix();
}

XBullet_Cannon::XBullet_Cannon(XGameObject* _game, const D3DVECTOR& _pos,
                               int _dir)
    : XBulletBase(_game, _pos), dir(_dir) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x018d);
    yaw = static_cast<float>(dir) * kPiOverFour;
    _UpdateWorldMatrix();
    shadow = new (std::nothrow) XShadow(game, 17.0f);
    radius = 8.0f;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    liveState = NORMAL;
}

XBullet_Cannon::~XBullet_Cannon() = default;

void XBullet_Cannon::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    // Pitch spins the model. The original uses the fixed cannon direction
    // for translation, so the shot does not loop back toward the barrel.
    pitch = NormaliseAngle(pitch + kCannonSpinRate);
    const D3DVECTOR previousPosition = pos;
    const float direction = static_cast<float>(dir) * kPiOverFour;
    pos.x += std::sin(direction) * kCannonSpeed;
    pos.z += std::cos(direction) * kCannonSpeed;

    if (localCounter % 11 == 0)
        game->particleList->CreateSmoke(pos);

    if (localCounter > 15) {
        if (CollidesWithWorld(game, pos) ||
            _CollisionCheck_Hero(*game->heroA) ||
            _CollisionCheck_Hero(*game->heroB)) {
            game->particleList->CreateBulletExplode(previousPosition);
            liveState = NON;
            return;
        }
    }
    _UpdateWorldMatrix();
}

XBullet_CannonRBall::XBullet_CannonRBall(XGameObject* _game,
                                         const D3DVECTOR& _pos,
                                         float direction)
    : XBulletBase(_game, _pos), verticalSpeed(0.0f) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x01f2);
    yaw = direction;
    _UpdateWorldMatrix();
    shadow = new (std::nothrow) XShadow(game, 19.0f);
    radius = kBulletImpactRadius;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    liveState = NORMAL;
}

XBullet_CannonRBall::~XBullet_CannonRBall() = default;

void XBullet_CannonRBall::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    // Offset 0x20 in the original is model pitch; yaw remains the launch
    // direction used for the horizontal movement below.
    pitch = NormaliseAngle(pitch + kRBallSpinRate);
    const D3DVECTOR previousPosition = pos;
    verticalSpeed -= kRBallGravity;
    if (verticalSpeed < -4.0f)
        verticalSpeed = -4.0f;

    float desiredY = pos.y + verticalSpeed - radius;
    if (game->map->CollisionCheckY(desiredY, pos.x, pos.z))
        verticalSpeed = 0.0f;
    pos.y = desiredY + radius;
    pos.x += std::sin(yaw);
    pos.z += std::cos(yaw);

    if (localCounter % 15 == 0)
        game->particleList->CreateSmoke(pos);

    if (localCounter > 25) {
        if (CollidesWithWorld(game, pos) ||
            _CollisionCheck_Hero(*game->heroA) ||
            _CollisionCheck_Hero(*game->heroB)) {
            game->particleList->CreateBulletExplode(previousPosition);
            liveState = NON;
            return;
        }
        if (pos.y < kFalloutY) {
            liveState = NON;
            return;
        }
        if (game->map->UseWater() && pos.y < kWaterY) {
            if (pos.y > kWaterBottomY) {
                D3DVECTOR wavePosition = pos;
                wavePosition.y = kWaterWaveY;
                game->particleList->CreateWaterWave(wavePosition, 0, 1);
            }
            game->particleList->CreateBulletExplode(previousPosition);
            liveState = NON;
            return;
        }
    }
    _UpdateWorldMatrix();
}

XBullet_NeedleBall::XBullet_NeedleBall(XGameObject* _game,
                                       const D3DVECTOR& _pos,
                                       float direction)
    : XBulletBase(_game, _pos), speedFactor(1.0f), verticalSpeed(0.0f),
      targetHero(nullptr) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x01f0);
    yaw = direction;
    _UpdateWorldMatrix();
    shadow = new (std::nothrow) XShadow(game, 19.0f);
    radius = kBulletImpactRadius;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    targetHero = game->GetCloserHero(pos);
    liveState = NORMAL;
}

XBullet_NeedleBall::~XBullet_NeedleBall() = default;

void XBullet_NeedleBall::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    verticalSpeed -= kNeedleGravity;
    if (verticalSpeed < -4.0f)
        verticalSpeed = -4.0f;
    float desiredY = pos.y + verticalSpeed - radius;
    if (game->map->CollisionCheckY(desiredY, pos.x, pos.z)) {
        verticalSpeed = 0.0f;
        speedFactor += 0.01f;
        if (speedFactor > 5.0f)
            speedFactor = 5.0f;
    }
    pos.y = desiredY + radius;

    if (localCounter < 500) {
        const D3DVECTOR targetPosition = targetHero->GetCenterPos();
        const float desiredYaw = FindDirectionXZ(pos, targetPosition);
        yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw, 0.00523599f);
    }
    pitch = NormaliseAngle(pitch + speedFactor * 0.0331613f);
    const float horizontalSpeed = speedFactor * kHalf;
    pos.x += horizontalSpeed * std::sin(yaw);
    pos.z += horizontalSpeed * std::cos(yaw);

    if (localCounter % 15 == 0)
        game->particleList->CreateSmoke(pos);

    if (localCounter > 20) {
        if (CollidesWithWorld(game, pos) ||
            _CollisionCheck_Hero(*game->heroA) ||
            _CollisionCheck_Hero(*game->heroB)) {
            game->particleList->CreateBulletExplode(pos);
            liveState = NON;
            return;
        }
        if (pos.y < kFalloutY) {
            liveState = NON;
            return;
        }
        if (game->map->UseWater() && pos.y < kWaterY) {
            CreateWaterImpact(game, pos);
            liveState = NON;
            return;
        }
    }
    _UpdateWorldMatrix();
}

XBullet_Rocket::XBullet_Rocket(XGameObject* _game, const D3DVECTOR& _pos)
    : XBulletBase(_game, _pos), subState(MOVEUP), speed(0.0f) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x0196);
    pitch = -kQuarterTurn;
    _UpdateWorldMatrix();
    shadow = new (std::nothrow) XShadow(game, 19.0f);
    radius = kBulletImpactRadius;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    liveState = NORMAL;
}

XBullet_Rocket::~XBullet_Rocket() = default;

void XBullet_Rocket::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;
    if (subState == MOVEUP)
        _ProcessFrame_MoveUp();
    else if (subState == LAUNCH)
        _ProcessFrame_Launch();
    _UpdateWorldMatrix();
}

void XBullet_Rocket::_ProcessFrame_MoveUp() {
    pos.y += kRocketMoveSpeed;
    const float desiredYaw = game->FindDirToCloserHero(pos);
    yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw,
                                    kRocketMoveTurnRate);

    if (_CollisionCheck_Hero(*game->heroA) ||
        _CollisionCheck_Hero(*game->heroB)) {
        game->particleList->CreateBulletExplode(pos);
        liveState = NON;
        return;
    }

    if (localCounter >= kRocketMoveFrames) {
        const D3DVECTOR& cameraLookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(kRocketLaunchSound, pos.z, cameraLookAt.z);
        game->particleList->CreateSmoke(pos);
        speed = kRocketLaunchSpeed;
        localCounter = 0;
        subState = LAUNCH;
    }
}

void XBullet_Rocket::_ProcessFrame_Launch() {
    XHeroBase* targetHero = game->GetCloserHero(pos);
    if (localCounter < 450) {
        const float desiredYaw = FindDirectionXZ(pos, targetHero->GetCenterPos());
        yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw, kRocketTurnRate);
    }
    if (localCounter > 10 && localCounter < 450) {
        const float desiredPitch = -FindPitch(pos, targetHero->GetCenterPos());
        pitch = MakeValueCloseTo_Constant(pitch, desiredPitch,
                                          kRocketPitchRate);
    }

    const float horizontalDistance = speed * std::cos(-pitch);
    pos.x += std::sin(yaw) * horizontalDistance;
    pos.y += std::sin(-pitch) * speed;
    pos.z += std::cos(yaw) * horizontalDistance;
    speed -= 0.017f;
    if (speed < 0.9f)
        speed = 0.9f;

    if (localCounter % 15 == 0)
        game->particleList->CreateSmoke(pos);

    if (CollidesWithWorld(game, pos) ||
        _CollisionCheck_Hero(*game->heroA) ||
        _CollisionCheck_Hero(*game->heroB)) {
        game->particleList->CreateBulletExplode(pos);
        liveState = NON;
        return;
    }
    if (pos.y < kFalloutY) {
        liveState = NON;
        return;
    }
    if (game->map->UseWater() && pos.y < kWaterY) {
        CreateWaterImpact(game, pos);
        liveState = NON;
    }
}

XBullet_Flame::XBullet_Flame(XGameObject* _game, const D3DVECTOR& _pos,
                             float _dirYaw, float _dirPitch)
    : XBulletBase(_game, _pos), subState(MOVE), speed(kFlameInitialSpeed),
      dirYaw(_dirYaw), dirPitch(_dirPitch), frame(0), particle(nullptr) {
    particle = new (std::nothrow)
        JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->SetTexture(0x0192);
        particle->Scale(MakeD3DVector(50.0f, 50.0f, 50.0f));
        particle->SetUV(0.0f, 0.25f, 0.0f, 0.25f, 0.0f);
        particle->SetWorldPos(pos);
    }
    radius = 10.0f;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    liveState = NORMAL;
}

XBullet_Flame::~XBullet_Flame() {
    delete particle;
    particle = nullptr;
}

void XBullet_Flame::Render() {
    if (liveState == NON)
        return;
    if (particle != nullptr) {
        particle->SetWorldPos(pos);
        particle->Render2(game->camera->GetViewMatrix());
    }
    if (sphere != nullptr && frame < 9) {
        sphere->SetPos(pos);
        sphere->Render();
    }
}

void XBullet_Flame::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    if (subState == MOVE) {
        const D3DVECTOR previousPosition = pos;
        const float horizontalSpeed = speed * std::cos(-dirPitch);
        pos.x += std::sin(dirYaw) * horizontalSpeed;
        pos.z += std::cos(dirYaw) * horizontalSpeed;
        pos.y += std::sin(-dirPitch) * speed;
        speed -= kFlameDeceleration;
        if (speed < 0.0f)
            speed = 0.0f;

        if (game->map->IsBlockedFloat(pos.x, pos.z, pos.y) ||
            game->staticObjList->CollisionCheck(pos) ||
            game->platformList->CollisionCheck(pos)) {
            pos = previousPosition;
            subState = STOP;
        }
    }

    const unsigned int tile = (localCounter >> 2) % 16;
    frame = static_cast<int>(tile);
    const float u = static_cast<float>(tile % 4) * 0.25f;
    const float v = static_cast<float>(tile / 4) * 0.25f;
    if (particle != nullptr)
        particle->SetUV(u, u + 0.25f, v, v + 0.25f, 0.0f);

    if (frame < 9) {
        _CollisionCheck_Hero(*game->heroA);
        _CollisionCheck_Hero(*game->heroB);
    }
    if (localCounter >= kFlameFalloutFrames)
        liveState = NON;
}

XBullet_WizardFire::XBullet_WizardFire(XGameObject* _game,
                                       const D3DVECTOR& _pos, float _yaw)
    : XBulletBase(_game, _pos), speed(0.0f), scale(0.0f) {
    model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x029d);
    yaw = _yaw;
    if (model != nullptr) {
        D3DVECTOR zeroScale;
        zeroScale.x = zeroScale.y = zeroScale.z = 0.0f;
        model->SetScale(zeroScale);
    }
    _UpdateWorldMatrix();
    radius = 9.0f;
    sphere = new (std::nothrow) XCollideSphere(game->app, radius);
    shadow = new (std::nothrow) XShadow(game, radius * 2.0f);
    liveState = NORMAL;
}

XBullet_WizardFire::~XBullet_WizardFire() = default;

void XBullet_WizardFire::ProcessFrame() {
    XBulletBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    XHeroBase* targetHero = game->GetCloserHero(pos);
    if (localCounter > 40) {
        speed += kWizardAcceleration;
        if (speed > kWizardMaxSpeed)
            speed = kWizardMaxSpeed;
        if (localCounter % 12 == 0)
            game->particleList->CreateSmoke(pos);
    }

    const D3DVECTOR targetPosition = targetHero->GetCenterPos();
    const float desiredYaw = FindDirectionXZ(pos, targetPosition);
    yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw, kWizardYawRate);
    const float desiredPitch = -FindPitch(pos, targetPosition);
    pitch = MakeValueCloseTo_Constant(pitch, desiredPitch,
                                      kWizardPitchRate);

    const float horizontalSpeed = speed * std::cos(-pitch);
    pos.x += std::sin(yaw) * horizontalSpeed;
    pos.y += std::sin(-pitch) * speed;
    pos.z += std::cos(yaw) * horizontalSpeed;

    scale += kWizardScaleStep;
    if (scale > kWizardMaxScale)
        scale = kWizardMaxScale;
    if (model != nullptr) {
        D3DVECTOR modelScale;
        modelScale.x = modelScale.y = modelScale.z = scale;
        model->SetScale(modelScale);
    }
    _UpdateWorldMatrix();

    if (CollidesWithWorld(game, pos) ||
        _CollisionCheck_Hero(*game->heroA) ||
        _CollisionCheck_Hero(*game->heroB)) {
        game->particleList->CreateBulletExplode(pos);
        liveState = NON;
        return;
    }
    if (pos.y < kFalloutY) {
        liveState = NON;
        return;
    }
    if (game->map->UseWater() && pos.y < kWaterY) {
        CreateWaterImpact(game, pos);
        liveState = NON;
    }
}
