#include "recovered_enemy.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_object3d.hpp"
#include "recovered_particle.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr int kEnvironmentObjectSlots = 30;
constexpr float kPiOver2 = 1.5707963705062866f;
constexpr float kTorchFireDepthTolerance = 40.0f;
constexpr float kHeroFireDepthTolerance = 80.0f;
constexpr float kTorchFireParticleRadius = 2.5f;

JObject3DX* CreateTorchModel(XGameObject* game, WORD resourceId,
                             const D3DVECTOR& position) {
    if (game == nullptr || game->app == nullptr)
        return nullptr;
    JObject3DX* model =
        new (std::nothrow) JObject3DX(game->app->GetModelList(), resourceId);
    if (model != nullptr) {
        model->SetYaw(kPiOver2);
        model->SetPos(position);
        model->UpdateWorldMatrix();
    }
    return model;
}

void DeleteObject(JObject3DX*& object) {
    delete object;
    object = nullptr;
}

void DeleteObject(XShadowSimple*& object) {
    delete object;
    object = nullptr;
}

void DeleteObject(XCollideSphere*& object) {
    delete object;
    object = nullptr;
}
} // namespace

XTorchList::XTorchList(XGameObject* _game)
    : game(_game), array{}, numTorch(0), litTorch(0) {}

XTorchList::~XTorchList() { Empty(); }

int XTorchList::GetNumTorch() const { return numTorch; }

int XTorchList::GetLitTorch() const { return litTorch; }

XTorch* XTorchList::CreateTorch(const D3DVECTOR& position, int large) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;

    ++numTorch;
    array[slot] = new (std::nothrow) XTorch(game, position, large);
    return array[slot];
}

void XTorchList::Empty() {
    numTorch = 0;
    litTorch = 0;
    for (XTorch*& torch : array) {
        delete torch;
        torch = nullptr;
    }
}

int XTorchList::CollisionCheck_Fire(const XHeroFire& fire) {
    for (XTorch* torch : array) {
        if (torch == nullptr)
            break;
        if (torch->CollisionCheck_Fire(fire)) {
            ++litTorch;
            return 1;
        }
    }
    return 0;
}

void XTorchList::ProcessFrame() {
    for (XTorch* torch : array) {
        if (torch == nullptr)
            break;
        torch->ProcessFrame();
    }
}

void XTorchList::Render() {
    for (XTorch* torch : array) {
        if (torch == nullptr)
            break;
        torch->Render();
    }
}

int XTorchList::GetNullIndex() const {
    for (int index = 0; index < kEnvironmentObjectSlots; ++index) {
        if (array[index] == nullptr)
            return index;
    }
    return -1;
}

XTorch::XTorch(XGameObject* _game, const D3DVECTOR& _pos, int _large)
    : game(_game), localCounter(0), large(_large), pos(_pos), floorLevel(-1),
      fireSpawnPos(MakeD3DVector(0.0f, 0.0f, 0.0f)), fireCheckPos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      fireCheckRadius(0.0f), heroCheckRadius(0.0f), fireOn(0), model(nullptr),
      shadow(nullptr), sphere(nullptr) {
    const bool isLarge = (large != 0);
    model = CreateTorchModel(game, isLarge ? 0x0186 : 0x018b, pos);

    const float colliderWidth = 28.0f;
    const float colliderHeight = isLarge ? 76.0f : 50.0f;
    const float flameHeight = isLarge ? 76.0f : 50.0f;
    if (game != nullptr && game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(pos, colliderWidth,
                                              colliderHeight);

    fireCheckPos = pos;
    fireCheckPos.y += flameHeight;
    fireCheckRadius = 14.0f;
    heroCheckRadius = 24.0f;

    fireSpawnPos = fireCheckPos;
    fireSpawnPos.x += 8.0f;
    fireSpawnPos.y += 14.5f;

    if (game != nullptr) {
        shadow = new (std::nothrow) XShadowSimple(game, 34.0f);
        if (shadow != nullptr)
            shadow->SetPosXZ(pos);
    }
}

XTorch::~XTorch() {
    DeleteObject(model);
    DeleteObject(shadow);
    DeleteObject(sphere);
}

int XTorch::CollisionCheck_Fire(const XHeroFire& fire) {
    if (fireOn != 0)
        return 0;

    const D3DVECTOR& firePos = fire.GetPos();
    if (std::fabs(pos.z - firePos.z) > kTorchFireDepthTolerance)
        return 0;

    const float distance = ApproxDistance(fireCheckPos, firePos);
    if (distance >= fireCheckRadius + fire.GetRadius())
        return 0;

    _TurnOnFire();
    return 1;
}

void XTorch::SetFloorLevel(int _floorLevel) {
    floorLevel = _floorLevel;
    if (shadow != nullptr)
        shadow->SetFloorLevel(floorLevel);
}

void XTorch::Render() {
    if (game == nullptr || game->camera == nullptr ||
        !game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (shadow != nullptr)
        shadow->Render();
}

void XTorch::ProcessFrame() {
    ++localCounter;
    if (fireOn != 0 && localCounter % 12 == 0 && game != nullptr &&
        game->particleList != nullptr) {
        const D3DVECTOR particlePos =
            RandomPosXZ(fireSpawnPos, kTorchFireParticleRadius);
        game->particleList->CreateTorchFire2(particlePos);
    }

    if (game == nullptr)
        return;
    if (game->heroA != nullptr)
        _CollisionCheck_Hero(*game->heroA);
    if (game->heroB != nullptr)
        _CollisionCheck_Hero(*game->heroB);
}

int XTorch::_CollisionCheck_Hero(XHeroBase& hero) {
    if (fireOn == 0 || hero.GetLiveState() != XHeroBase::NORMAL)
        return 0;

    const D3DVECTOR& heroPos = hero.GetPos();
    if (std::fabs(pos.z - heroPos.z) > kHeroFireDepthTolerance)
        return 0;
    if (ApproxDistance(fireCheckPos, heroPos) >= heroCheckRadius)
        return 0;

    hero.Damage();
    hero.KnockBack(pos);
    return 1;
}

void XTorch::_TurnOnFire() {
    if (fireOn != 0)
        return;

    if (game != nullptr) {
        if (game->app != nullptr && game->camera != nullptr) {
            const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x026c, pos.z, cameraPos.z);
        }
        if (game->particleList != nullptr)
            game->particleList->CreateTorchFire1(fireSpawnPos);
    }
    fireOn = 1;
}
