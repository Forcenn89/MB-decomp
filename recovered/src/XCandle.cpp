#include "recovered_enemy.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_particle.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <new>

namespace {
constexpr int kEnvironmentObjectSlots = 30;
constexpr float kPiOver2 = 1.5707963705062866f;
constexpr float kCandleX = 19.8f;
constexpr float kCandleY = 175.0f;
constexpr float kCandleFlameHeight = 22.0f;
constexpr float kCandleCollisionWidth = 25.0f;
constexpr float kCandleCollisionHeight = 12.0f;
constexpr float kCandleParticleSpread = 6.0f;

} // namespace

XCandleList::XCandleList(XGameObject* _game) : game(_game), array{} {}

XCandleList::~XCandleList() { Empty(); }

XCandle* XCandleList::CreateCandle(const D3DVECTOR& position) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;
    array[slot] = new (std::nothrow) XCandle(game, position);
    return array[slot];
}

void XCandleList::Empty() {
    for (XCandle*& candle : array) {
        delete candle;
        candle = nullptr;
    }
}

int XCandleList::CollisionCheck(const D3DVECTOR& position) const {
    for (const XCandle* candle : array) {
        if (candle == nullptr)
            break;
        if (candle->GetCollideBox().CollisionCheck(position))
            return 1;
    }
    return 0;
}

int XCandleList::CollisionCheckX(float& desiredX,
                                 const XCollideBox& otherBox,
                                 int ignoreY) const {
    int result = 0;
    for (const XCandle* candle : array) {
        if (candle == nullptr)
            break;
        result |= candle->GetCollideBox().CollisionCheckX(
            desiredX, otherBox, ignoreY);
    }
    return result;
}

int XCandleList::CollisionCheckZ(float& desiredZ,
                                 const XCollideBox& otherBox,
                                 int ignoreY) const {
    int result = 0;
    for (const XCandle* candle : array) {
        if (candle == nullptr)
            break;
        result |= candle->GetCollideBox().CollisionCheckZ(
            desiredZ, otherBox, ignoreY);
    }
    return result;
}

int XCandleList::CollisionCheckY(float& desiredY,
                                 const XCollideBox& otherBox) const {
    int result = 0;
    for (const XCandle* candle : array) {
        if (candle == nullptr)
            break;
        result |= candle->GetCollideBox().CollisionCheckY(desiredY, otherBox);
    }
    return result;
}

void XCandleList::ProcessFrame() {
    for (XCandle* candle : array) {
        if (candle == nullptr)
            break;
        candle->ProcessFrame();
    }
}

void XCandleList::Render() {
    for (XCandle* candle : array) {
        if (candle == nullptr)
            break;
        candle->Render();
    }
}

int XCandleList::GetNullIndex() const {
    for (int index = 0; index < kEnvironmentObjectSlots; ++index) {
        if (array[index] == nullptr)
            return index;
    }
    return -1;
}

XCandle::XCandle(XGameObject* _game, const D3DVECTOR& _pos)
    : game(_game), localCounter(0), pos(MakeD3DVector(kCandleX, kCandleY, _pos.z)),
      firePos(MakeD3DVector(0.0f, 0.0f, 0.0f)), model(nullptr), collideBox(nullptr) {
    firePos = pos;
    firePos.y += kCandleFlameHeight;

    if (game != nullptr && game->app != nullptr) {
        model = new (std::nothrow)
            JObject3DX(game->app->GetModelList(), 0x01f8);
        if (model != nullptr) {
            model->SetYaw(kPiOver2);
            model->SetPos(pos);
            model->UpdateWorldMatrix();
        }

        collideBox = new (std::nothrow)
            XCollideBox(game->app, kCandleCollisionWidth,
                        kCandleCollisionHeight);
        if (collideBox != nullptr)
            collideBox->SetPos(pos);
    }

    if (game != nullptr && game->particleList != nullptr) {
        D3DVECTOR fireStart = firePos;
        fireStart.x += kCandleParticleSpread;
        fireStart.y += kCandleParticleSpread;
        game->particleList->CreateCandleFire1(fireStart);
    }
    localCounter = static_cast<unsigned int>(Random(15));
}

XCandle::~XCandle() {
    delete model;
    model = nullptr;
    delete collideBox;
    collideBox = nullptr;
}

const XCollideBox& XCandle::GetCollideBox() const { return *collideBox; }

void XCandle::Render() {
    if (game == nullptr || game->camera == nullptr ||
        !game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (collideBox != nullptr)
        collideBox->Render();
}

void XCandle::ProcessFrame() {
    ++localCounter;
    if (localCounter % 15 == 0 && game != nullptr &&
        game->particleList != nullptr) {
        const D3DVECTOR particlePos =
            RandomPosXZ(firePos, kCandleParticleSpread);
        game->particleList->CreateCandleFire2(particlePos);
    }
}
