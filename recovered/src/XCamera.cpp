#include "recovered_camera.hpp"

#include "recovered_map.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <cstring>

namespace {

constexpr float kAngleStepPerFrame = 0.008726646192371845f;
constexpr float kMinimumVerticalAngle = 0.2f;
constexpr float kMaximumVerticalAngle = 1.4207963943481445f;
constexpr float kFullTurn = 6.2831854820251465f;
constexpr float kShakeDecayPerFrame = 0.02f;
constexpr float kMaximumHeroSeparation = 240.0f;

int HeroLiveState(const void* hero) {
    // XHeroBase::liveState is at +0x0c in the PDB class layout.
    int liveState;
    std::memcpy(&liveState,
                static_cast<const unsigned char*>(hero) + 0x0c,
                sizeof(liveState));
    return liveState;
}

float HeroPositionZ(const void* hero) {
    // XHeroBase::pos starts at +0x28 and _D3DVECTOR::z is its third float.
    float positionZ;
    std::memcpy(&positionZ,
                static_cast<const unsigned char*>(hero) + 0x30,
                sizeof(positionZ));
    return positionZ;
}

bool IsTrackingHero(const void* hero) {
    const int liveState = HeroLiveState(hero);
    return liveState != 0 && liveState != 4 && liveState != 5;
}

} // namespace

XCamera::XCamera(XApplication* application)
    : app(application),
      state(NON),
      localTime(0),
      lookAtPos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      refPos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      distance(0.0f),
      verticalAngle(0.0f),
      horizontalAngle(0.0f),
      minLookAtZ(0.0f),
      maxLookAtZ(0.0f),
      shakeMagnitude(0.0f),
      viewMatrix{} {
    D3DUtil_SetIdentityMatrix(viewMatrix);
}

XCamera::~XCamera() = default;

void XCamera::ResetForGame(XGameObject* game) {
    distance = 340.0f;
    verticalAngle = 0.6108652353286743f;
    horizontalAngle = 1.5707963705062866f;
    minLookAtZ = 160.0f;
    maxLookAtZ = static_cast<float>(game->map->GetMapSizeZ() - 4) * 40.0f;

    lookAtPos = MakeD3DVector(140.0f, 120.0f, minLookAtZ);
    refPos = lookAtPos;
    _UpdateLookAtPos(minLookAtZ);
    _UpdateViewMatrix();
    state = WAIT;
    localTime = 0;
}

void XCamera::ResetForTitle() {
    distance = 500.0f;
    verticalAngle = 0.0f;
    horizontalAngle = 3.1415927410125732f;
    lookAtPos = MakeD3DVector(0.0f, 0.0f, 0.0f);
    refPos = MakeD3DVector(0.0f, 0.0f, 0.0f);
    _UpdateViewMatrix();
    state = WAIT;
    localTime = 0;
}

void XCamera::ResetForEnding() {
    distance = 500.0f;
    verticalAngle = 0.0f;
    horizontalAngle = 3.1415927410125732f;
    lookAtPos = MakeD3DVector(0.0f, -60.0f, 0.0f);
    refPos = MakeD3DVector(0.0f, 0.0f, 0.0f);
    _UpdateViewMatrix();
    state = WAIT;
    localTime = 0;
}

void XCamera::DoSetTransform() {
    if (state != NON)
        app->GetD3DDevice()->SetTransform(D3DTRANSFORMSTATE_VIEW, &viewMatrix);
}

XCamera::STATE XCamera::GetState() const {
    return state;
}

const D3DMATRIX& XCamera::GetViewMatrix() const {
    return viewMatrix;
}

const D3DVECTOR& XCamera::GetLookAtPos() const {
    return lookAtPos;
}

void XCamera::IncrVerticalAngle(unsigned long frameCount) {
    verticalAngle += static_cast<float>(frameCount) * kAngleStepPerFrame;
    if (verticalAngle > kMaximumVerticalAngle)
        verticalAngle = kMaximumVerticalAngle;
}

void XCamera::DecrVerticalAngle(unsigned long frameCount) {
    verticalAngle -= static_cast<float>(frameCount) * kAngleStepPerFrame;
    if (verticalAngle < kMinimumVerticalAngle)
        verticalAngle = kMinimumVerticalAngle;
}

BYTE XCamera::IsVisible(const D3DVECTOR& pos) const {
    return static_cast<BYTE>(std::fabs(lookAtPos.z - pos.z) < 400.0f);
}

BYTE XCamera::IsUpdatable(const D3DVECTOR& pos) const {
    return static_cast<BYTE>(std::fabs(lookAtPos.z - pos.z) < 480.0f);
}

void XCamera::StartShaking(float magnitude) {
    shakeMagnitude = magnitude;
}

void XCamera::ProcessFrame(XGameObject* game) {
    ++localTime;
    if (state != WAIT)
        return;

    const bool trackA = IsTrackingHero(game->heroA);
    const bool trackB = IsTrackingHero(game->heroB);
    const float heroAZ = HeroPositionZ(game->heroA);
    const float heroBZ = HeroPositionZ(game->heroB);

    if (trackA && !trackB) {
        _UpdateLookAtPos(heroAZ);
    } else if (!trackA && trackB) {
        _UpdateLookAtPos(heroBZ);
    } else if (trackA && trackB) {
        float fartherZ = heroAZ;
        if (heroBZ > fartherZ)
            fartherZ = heroBZ;
        float separation = std::fabs(heroAZ - heroBZ);
        if (separation > kMaximumHeroSeparation)
            separation = kMaximumHeroSeparation;
        _UpdateLookAtPos(fartherZ - separation * 0.5f);
    }

    _UpdateShake();
    _UpdateViewMatrix();
}

void XCamera::_UpdateLookAtPos(float targetZ) {
    if (minLookAtZ > targetZ)
        targetZ = minLookAtZ;
    else if (targetZ > maxLookAtZ)
        targetZ = maxLookAtZ;

    lookAtPos.z = MakeValueCloseTo(lookAtPos.z, targetZ,
                                   0.5f, 0.5f, 5.0f);
    refPos.z = lookAtPos.z;
}

void XCamera::_UpdateShake() {
    if (!(shakeMagnitude > 0.0f))
        return;

    float phase = static_cast<float>(localTime % 8);
    phase /= 8.0f;
    phase *= kFullTurn;
    lookAtPos.y = 120.0f + std::sin(phase) * shakeMagnitude;

    shakeMagnitude -= kShakeDecayPerFrame;
    if (shakeMagnitude < 0.0f)
        shakeMagnitude = 0.0f;
}

void XCamera::_UpdateViewMatrix() {
    const float sinVertical = std::sin(verticalAngle);
    const float cosVertical = std::cos(verticalAngle);
    const float horizontalRadius = cosVertical * distance;
    D3DVECTOR eye = MakeD3DVector(
        refPos.x + std::sin(horizontalAngle) * horizontalRadius,
        refPos.y + sinVertical * distance,
        refPos.z + std::cos(horizontalAngle) * horizontalRadius);
    D3DVECTOR up = MakeD3DVector(0.0f, 1.0f, 0.0f);
    D3DUtil_SetViewMatrix(viewMatrix, eye, lookAtPos, up);
}
