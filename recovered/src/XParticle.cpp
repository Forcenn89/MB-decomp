#include "recovered_map_object.hpp"

#include "recovered_camera.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr int kParticleSlots = 300;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPiOverThree = 2.0943951023931954923f;
constexpr float kRadiansPerDegree = 0.01745329251994329577f;



void SetUniformScale(JObject3DBase* object, float scale) {
    if (object != nullptr)
        object->SetScale(MakeD3DVector(scale, scale, scale));
}

void MultiplyScale(JObject3DBase* object, float scale) {
    if (object != nullptr)
        object->Scale(MakeD3DVector(scale, scale, scale));
}

void SetAtlasTile(JObject3D_Rect* object, unsigned int tile,
                  unsigned int columns, unsigned int rows) {
    if (object == nullptr || columns == 0 || rows == 0)
        return;

    const float tileWidth = 1.0f / static_cast<float>(columns);
    const float tileHeight = 1.0f / static_cast<float>(rows);
    const unsigned int column = tile % columns;
    const unsigned int row = tile / columns;
    const float u0 = static_cast<float>(column) * tileWidth;
    const float v0 = static_cast<float>(row) * tileHeight;
    object->SetUV(u0, u0 + tileWidth, v0, v0 + tileHeight, 0.0f);
}

void SetFlashTile(JObject3D_Rect* object, unsigned int tile) {
    SetAtlasTile(object, tile, 3, 3);
}

template <class T>
void StoreParticle(XParticleBase** slots, int index, T* particle) {
    if (slots != nullptr && index >= 0 && index < kParticleSlots)
        slots[index] = particle;
    else
        delete particle;
}

} // namespace

XParticleList::XParticleList(XGameObject* _game)
    : game(_game), _arrayPointer(0), particleArray{} {}

XParticleList::~XParticleList() { Empty(); }

void XParticleList::CreateEnemyExplode(const D3DVECTOR& position, int large) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_EnemyExplode(game, position, large));
}

void XParticleList::CreateBulletExplode(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_BulletExplode(game, position));
}

void XParticleList::CreateHeroFireSmoke(const D3DVECTOR& position, int typeA,
                                        int large) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_HeroFireSmoke(
                          game, position, typeA, large));
}

void XParticleList::CreateHeroFireFlash(const D3DVECTOR& position, int typeA,
                                        int large) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_HeroFireFlash(
                          game, position, typeA, large));
}

void XParticleList::CreateWizardFireFlash(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_WizardFireFlash(game, position));
}

void XParticleList::CreateHeroWarpPhoton(int typeA) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_HeroWarpPhoton(game, typeA));
}

void XParticleList::CreateTorchFire1(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_TorchFire1(game, position));
}

void XParticleList::CreateTorchFire2(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_TorchFire2(game, position));
}

void XParticleList::CreateCandleFire1(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_CandleFire1(game, position));
}

void XParticleList::CreateCandleFire2(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_CandleFire2(game, position));
}

void XParticleList::CreateWaterWave(const D3DVECTOR& position, int large,
                                    int playSound) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_WaterWave(
                          game, position, large, playSound));
}

void XParticleList::CreateWarpRing(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_WarpRing(game, position));
}

void XParticleList::CreateSmoke(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_Smoke(game, position));
}

void XParticleList::CreateLampSteam(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_LampSteam(game, position));
}

void XParticleList::CreateGetCoinEffect(const D3DVECTOR& position) {
    D3DVECTOR direction = MakeD3DVector(0.0f, 0.0f, 0.0f);
    float angle = -kPi * 0.5f;
    for (int i = 0; i < 3; ++i, angle += kTwoPiOverThree) {
        const int index = GetNullIndex();
        if (index < 0)
            continue;

        direction.x = std::sin(angle);
        direction.y = 3.0f;
        direction.z = std::cos(angle);
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_GetCoinParticle(
                          game, position, direction));
    }
}

void XParticleList::CreateLandEffect(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_LandEffect(game, position));
}

void XParticleList::CreateHammerEffect(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index >= 0)
        StoreParticle(particleArray, index,
                      new (std::nothrow) XParticle_HammerEffect(game, position));
}

void XParticleList::Empty() {
    for (XParticleBase*& particle : particleArray) {
        delete particle;
        particle = nullptr;
    }
}

void XParticleList::ProcessFrame() {
    for (XParticleBase*& particle : particleArray) {
        if (particle == nullptr)
            continue;

        particle->ProcessFrame();
        if (particle->GetState() == XParticleBase::NON) {
            delete particle;
            particle = nullptr;
        }
    }
}

void XParticleList::Render(const D3DMATRIX& viewMatrix) {
    for (XParticleBase* particle : particleArray) {
        if (particle != nullptr)
            particle->Render(viewMatrix);
    }
}

int XParticleList::GetNullIndex() {
    const unsigned short start = _arrayPointer;
    int index = -1;
    do {
        const unsigned short current = _arrayPointer;
        if (particleArray[current] == nullptr)
            index = current;
        _arrayPointer = static_cast<unsigned short>((current + 1) % kParticleSlots);
    } while (index < 0 && _arrayPointer != start);
    return index;
}

XParticleBase::XParticleBase(XGameObject* _game, const D3DVECTOR& position)
    : game(_game), localCounter(0), state(NON), pos(position), billboard(1),
      particle(nullptr) {}

XParticleBase::~XParticleBase() {
    delete particle;
    particle = nullptr;
}

const XParticleBase::STATE& XParticleBase::GetState() const { return state; }

void XParticleBase::Render(const D3DMATRIX& viewMatrix) {
    if (state != NORMAL || particle == nullptr)
        return;

    particle->SetWorldPos(pos);
    if (billboard != 0) {
        particle->Render2(viewMatrix);
    } else {
        particle->UpdateWorldMatrix();
        particle->Render();
    }
}

void XParticleBase::ProcessFrame() {
    if (state != NON)
        ++localCounter;
}

XParticle_EnemyExplode::XParticle_EnemyExplode(
    XGameObject* _game, const D3DVECTOR& position, int large)
    : XParticleBase(_game, position) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->SetTexture(0x0190);
        MultiplyScale(particle, large != 0 ? 180.0f : 100.0f);
        SetAtlasTile(particle, 0, 4, 4);
    }
    state = NORMAL;
}

XParticle_EnemyExplode::~XParticle_EnemyExplode() {}

void XParticle_EnemyExplode::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    SetAtlasTile(particle, (localCounter / 6u) % 16u, 4, 4);
    if (localCounter >= 96u)
        state = NON;
}

XParticle_BulletExplode::XParticle_BulletExplode(
    XGameObject* _game, const D3DVECTOR& position)
    : XParticleBase(_game, position) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->SetTexture(0x0192);
        MultiplyScale(particle, 60.0f);
        SetAtlasTile(particle, 0, 4, 4);
    }
    state = NORMAL;
    if (game != nullptr && game->app != nullptr && game->camera != nullptr)
        game->app->PlaySoundA(0x0279, pos.z,
                              game->camera->GetLookAtPos().z);
}

XParticle_BulletExplode::~XParticle_BulletExplode() {}

void XParticle_BulletExplode::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    SetAtlasTile(particle, (localCounter / 4u) % 16u, 4, 4);
    if (localCounter >= 64u)
        state = NON;
}

XParticle_HeroFireSmoke::XParticle_HeroFireSmoke(
    XGameObject* _game, const D3DVECTOR& position, int typeA, int large)
    : XParticleBase(_game, position), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 17.0f);
        if (large == 0)
            MultiplyScale(particle, 0.8f);
        particle->SetTexture(typeA != 0 ? 0x015d : 0x0185);
    }
    state = NORMAL;
}

XParticle_HeroFireSmoke::~XParticle_HeroFireSmoke() {}

void XParticle_HeroFireSmoke::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    alpha -= 0.05f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 0.97f);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_HeroFireFlash::XParticle_HeroFireFlash(
    XGameObject* _game, const D3DVECTOR& position, int typeA, int large)
    : XParticleBase(_game, position), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Rect(game->app, 1.5f, 1.0f);
    if (particle != nullptr) {
        particle->Rotate(JAXIS_Z, -kPi * 0.5f);
        particle->UsePerspective(1);
        particle->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        particle->SetFilterState(JObject3D::FILTER_LINEAR);
        MultiplyScale(particle, 70.0f);
        if (large == 0)
            MultiplyScale(particle, 0.9f);
        particle->SetTexture(typeA != 0 ? 0x0194 : 0x0195);
    }
    billboard = 0;
    state = NORMAL;
    _SetTextureRandomly();
}

XParticle_HeroFireFlash::~XParticle_HeroFireFlash() {}

void XParticle_HeroFireFlash::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    alpha -= 0.06f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 0.94f);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
        _SetTextureRandomly();
    } else {
        state = NON;
    }
}

void XParticle_HeroFireFlash::_SetTextureRandomly() {
    SetFlashTile(particle, static_cast<unsigned int>(Random(9)));
}

XParticle_WizardFireFlash::XParticle_WizardFireFlash(
    XGameObject* _game, const D3DVECTOR& position)
    : XParticleBase(_game, position), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 150.0f);
        particle->SetTexture(0x0194);
    }
    state = NORMAL;
    _SetTextureRandomly();
}

XParticle_WizardFireFlash::~XParticle_WizardFireFlash() {}

void XParticle_WizardFireFlash::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    alpha -= 0.12f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 0.95f);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
        _SetTextureRandomly();
    } else {
        state = NON;
    }
}

void XParticle_WizardFireFlash::_SetTextureRandomly() {
    SetFlashTile(particle, static_cast<unsigned int>(Random(9)));
}

XParticle_HeroWarpPhoton::XParticle_HeroWarpPhoton(XGameObject* _game,
                                                   int _typeA)
    : XParticleBase(_game, MakeD3DVector(0.0f, 0.0f, 0.0f)), typeA(_typeA),
      anglePos(0.0f), heightOffset(0.0f), distToHero(0.0f), distFactor(0.0f),
      rotSpeed(0.0f), rotSpeedFactor(0.0f), alpha(0.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 18.0f);
        particle->SetTexture(typeA != 0 ? 0x015c : 0x0184);
    }
    heightOffset = UnitRand() * 40.0f;
    distFactor = RandomF(0.9f, 1.2f);
    distToHero = 70.0f * distFactor;
    rotSpeedFactor = RandomF(0.6f, 1.0f);
    rotSpeed = 2.0f * rotSpeedFactor;
    _UpdatePosition();
    state = NORMAL;
}

XParticle_HeroWarpPhoton::~XParticle_HeroWarpPhoton() {}

void XParticle_HeroWarpPhoton::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    const float phase = static_cast<float>(localCounter) / 300.0f * kPi;
    const float wave = std::sin(phase);
    if (localCounter < 300u) {
        distToHero = (1.0f - wave) * 48.0f + 22.0f;
        rotSpeed = 6.0f * wave + 0.1f;
    } else {
        distToHero = 22.0f;
        rotSpeed = 8.0f;
    }
    distToHero *= distFactor;
    rotSpeed *= rotSpeedFactor;
    anglePos = NormaliseAngle(anglePos - kRadiansPerDegree * rotSpeed);
    _UpdatePosition();

    if (localCounter < 100u) {
        alpha = static_cast<float>(localCounter) / 100.0f;
    } else if (localCounter >= 500u) {
        alpha = static_cast<float>(600u - localCounter) / 100.0f;
    } else {
        alpha = 1.0f;
    }
    alpha *= 0.5f;
    if (particle != nullptr)
        particle->SetAlphaFactor(alpha);

    if (localCounter % 5u == 0u && game != nullptr &&
        game->particleList != nullptr) {
        game->particleList->CreateHeroFireSmoke(pos, typeA, 1);
    }
    if (localCounter >= 600u)
        state = NON;
}

void XParticle_HeroWarpPhoton::_UpdatePosition() {
    const XHeroBase* hero = typeA != 0
        ? static_cast<const XHeroBase*>(game->heroA)
        : static_cast<const XHeroBase*>(game->heroB);
    if (hero == nullptr)
        return;

    const D3DVECTOR& heroPos = hero->GetPos();
    pos.x = heroPos.x + std::sin(anglePos) * distToHero;
    pos.z = heroPos.z + std::cos(anglePos) * distToHero;
    pos.y = heroPos.y + heightOffset;
}

XParticle_TorchFire1::XParticle_TorchFire1(XGameObject* _game,
                                         const D3DVECTOR& position)
    : XParticleBase(_game, position), prevScale(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr)
        particle->SetTexture(0x0187);
    _SetRandomSize();
    state = NORMAL;
}

XParticle_TorchFire1::~XParticle_TorchFire1() {}

void XParticle_TorchFire1::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state == NORMAL && localCounter % 2u == 0u)
        _SetRandomSize();
}

void XParticle_TorchFire1::_SetRandomSize() {
    MultiplyScale(particle, 1.0f / prevScale);
    prevScale = RandomF(0.9f, 1.1f) * 110.0f;
    MultiplyScale(particle, prevScale);
}

XParticle_TorchFire2::XParticle_TorchFire2(XGameObject* _game,
                                         const D3DVECTOR& position)
    : XParticleBase(_game, position), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 34.0f);
        particle->SetTexture(0x0188);
    }
    state = NORMAL;
}

XParticle_TorchFire2::~XParticle_TorchFire2() {}

void XParticle_TorchFire2::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    pos.y += 1.6f;
    alpha -= 0.04f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 0.96f);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_CandleFire1::XParticle_CandleFire1(XGameObject* _game,
                                           const D3DVECTOR& position)
    : XParticleBase(_game, position), prevScale(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->SetTexture(0x0187);
        particle->SetAlphaFactor(0.7f);
    }
    _SetRandomSize();
    state = NORMAL;
}

XParticle_CandleFire1::~XParticle_CandleFire1() {}

void XParticle_CandleFire1::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state == NORMAL && localCounter % 2u == 0u)
        _SetRandomSize();
}

void XParticle_CandleFire1::_SetRandomSize() {
    MultiplyScale(particle, 1.0f / prevScale);
    prevScale = RandomF(0.9f, 1.1f) * 80.0f;
    MultiplyScale(particle, prevScale);
}

XParticle_CandleFire2::XParticle_CandleFire2(XGameObject* _game,
                                           const D3DVECTOR& position)
    : XParticleBase(_game, position), alpha(0.8f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 20.0f);
        particle->SetTexture(0x0188);
    }
    state = NORMAL;
}

XParticle_CandleFire2::~XParticle_CandleFire2() {}

void XParticle_CandleFire2::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    pos.y += 0.8f;
    alpha -= 0.05f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 0.965f);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_WaterWave::XParticle_WaterWave(XGameObject* _game,
                                         const D3DVECTOR& position,
                                         int large, int playSound)
    : XParticleBase(_game, position), scale(24.0f), scaleIncr(3.0f),
      alpha(1.0f) {
    if (large != 0) {
        scale *= 1.5f;
        scaleIncr = 3.5f;
    }
    particle = new (std::nothrow) JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->UsePerspective(1);
        particle->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        particle->SetFilterState(JObject3D::FILTER_LINEAR);
        particle->SetTexture(0x018f);
        SetUniformScale(particle, scale);
    }
    billboard = 0;
    state = NORMAL;
    if (playSound != 0 && game->app != nullptr && game->camera != nullptr)
        game->app->PlaySoundA(0x0278, pos.z,
                              game->camera->GetLookAtPos().z);
}

XParticle_WaterWave::~XParticle_WaterWave() {}

void XParticle_WaterWave::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    scale += scaleIncr;
    scaleIncr *= 0.95f;
    SetUniformScale(particle, scale);
    alpha *= 0.97f;
    if (alpha > 0.03f) {
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_WarpRing::XParticle_WarpRing(XGameObject* _game,
                                       const D3DVECTOR& position)
    : XParticleBase(_game, position), scale(15.0f), scaleIncr(3.0f),
      alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->UsePerspective(1);
        particle->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        particle->SetFilterState(JObject3D::FILTER_LINEAR);
        particle->SetTexture(0x01a5);
        SetUniformScale(particle, scale);
    }
    billboard = 0;
    state = NORMAL;
}

XParticle_WarpRing::~XParticle_WarpRing() {}

void XParticle_WarpRing::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    scale += scaleIncr;
    scaleIncr *= 0.985f;
    SetUniformScale(particle, scale);
    if (localCounter > 50u)
        alpha *= 0.975f;
    if (alpha > 0.03f) {
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_LandEffect::XParticle_LandEffect(XGameObject* _game,
                                           const D3DVECTOR& position)
    : XParticleBase(_game, position), scale(30.0f), scaleIncr(3.5f),
      alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->UsePerspective(1);
        particle->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        particle->SetFilterState(JObject3D::FILTER_LINEAR);
        particle->SetTexture(0x0295);
        SetUniformScale(particle, scale);
    }
    billboard = 0;
    state = NORMAL;
}

XParticle_LandEffect::~XParticle_LandEffect() {}

void XParticle_LandEffect::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    scale += scaleIncr;
    scaleIncr *= 0.92f;
    SetUniformScale(particle, scale);
    if (localCounter > 10u)
        alpha *= 0.92f;
    if (alpha > 0.03f) {
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_HammerEffect::XParticle_HammerEffect(XGameObject* _game,
                                               const D3DVECTOR& position)
    : XParticleBase(_game, position), scale(60.0f), scaleIncr(4.0f),
      alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        particle->UsePerspective(1);
        particle->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        particle->SetFilterState(JObject3D::FILTER_LINEAR);
        particle->SetTexture(0x0295);
        SetUniformScale(particle, scale);
    }
    billboard = 0;
    state = NORMAL;
}

XParticle_HammerEffect::~XParticle_HammerEffect() {}

void XParticle_HammerEffect::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    scale += scaleIncr;
    scaleIncr *= 0.92f;
    SetUniformScale(particle, scale);
    if (localCounter > 15u)
        alpha *= 0.92f;
    if (alpha > 0.03f) {
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_GetCoinParticle::XParticle_GetCoinParticle(
    XGameObject* _game, const D3DVECTOR& position,
    const D3DVECTOR& direction)
    : XParticleBase(_game, position), dir(direction), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 18.0f);
        particle->SetTexture(0x0294);
    }
    dir = Normalize(dir);
    state = NORMAL;
}

XParticle_GetCoinParticle::~XParticle_GetCoinParticle() {}

void XParticle_GetCoinParticle::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    pos.x += dir.x * 1.6f;
    pos.y += dir.y * 1.6f;
    pos.z += dir.z * 1.6f;
    if (localCounter > 20u)
        alpha *= 0.9f;
    if (alpha > 0.03f) {
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_Smoke::XParticle_Smoke(XGameObject* _game,
                                 const D3DVECTOR& position)
    : XParticleBase(_game, position), scaleIncr(0.12f), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 10.0f);
        particle->SetTexture(0x0198);
    }
    state = NORMAL;
}

XParticle_Smoke::~XParticle_Smoke() {}

void XParticle_Smoke::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    pos.y += 1.3f;
    alpha -= 0.015f;
    scaleIncr *= 0.9f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 1.0f + scaleIncr);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}

XParticle_LampSteam::XParticle_LampSteam(XGameObject* _game,
                                         const D3DVECTOR& position)
    : XParticleBase(_game, position), scaleIncr(0.1f), alpha(1.0f) {
    particle = new (std::nothrow) JObject3D_Particle(game->app, 1.0f, 1.0f);
    if (particle != nullptr) {
        MultiplyScale(particle, 6.0f);
        particle->SetTexture(0x0198);
    }
    state = NORMAL;
}

XParticle_LampSteam::~XParticle_LampSteam() {}

void XParticle_LampSteam::ProcessFrame() {
    XParticleBase::ProcessFrame();
    if (state != NORMAL)
        return;

    pos.y += 1.3f;
    alpha -= 0.007f;
    scaleIncr *= 0.962f;
    if (alpha > 0.05f) {
        MultiplyScale(particle, 1.0f + scaleIncr);
        if (particle != nullptr)
            particle->SetAlphaFactor(alpha);
    } else {
        state = NON;
    }
}
