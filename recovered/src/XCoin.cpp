#include "recovered_coin.hpp"

#include "recovered_camera.hpp"
#include "recovered_enemy.hpp"
#include "recovered_object3d.hpp"
#include "recovered_standard.hpp"

#include <cmath>
#include <new>

namespace {
constexpr float kCoinModelScaleSmall = 0.35f;
constexpr float kCoinModelScaleMedium = 0.60f;
constexpr float kCoinShadowScaleFactor = 40.0f;
constexpr float kCoinRadiusDivisor = 2.0f;
constexpr float kInitialRotationSpeed = 1.5f;
constexpr float kEnemyDropRotationSpeed = 15.0f;
constexpr float kFullTurn = 6.28318548f;
constexpr float kRotationLimit = 1.8f;
constexpr float kRotationDecay = 0.02f;
constexpr float kRadiansPerDegree = 0.0174532924f;
constexpr float kFloorSpacing = 25.0f;
constexpr float kGravity = 0.08f;
constexpr float kBounceDamping = 0.8f;
constexpr float kBounceSoundThreshold = 1.6f;
constexpr float kSettleSpeed = 0.8f;
constexpr float kFallOutY = -200.0f;
constexpr float kInitialBounceSpeed = 3.0f;
constexpr float kMaximumFallSpeed = -4.0f;

JObject3DX* CreateCoinModel(XGameObject* game, WORD modelId) {
    if (game == nullptr || game->app == nullptr)
        return nullptr;
    return new (std::nothrow)
        JObject3DX(game->app->GetModelList(), modelId);
}

} // namespace

XCoinList::XCoinList(XGameObject* _game) : game(_game), coinArray{} {}

XCoinList::~XCoinList() { Empty(); }

XCoin* XCoinList::CreateCoin(const D3DVECTOR& position) {
    const int index = GetNullIndex();
    if (index < 0)
        return nullptr;

    XCoin* coin = new (std::nothrow) XCoin(game, position, XCoin::MEDIUM);
    coinArray[index] = coin;
    if (coin != nullptr)
        coin->SetMoveState(XCoin::STAY);
    return coin;
}

XCoin* XCoinList::CreateHeart(const XEnemyBase& enemy) {
    const int index = GetNullIndex();
    if (index < 0)
        return nullptr;

    XCoin* coin = new (std::nothrow)
        XCoin(game, enemy.GetPos(), XCoin::HEART);
    coinArray[index] = coin;
    if (coin != nullptr) {
        coin->SetFloorLevel(enemy.GetFloorLevel());
        coin->SetRotationSpeed(kEnemyDropRotationSpeed);
        coin->SetMoveState(XCoin::BOUNCE);
    }
    return coin;
}

XCoin* XCoinList::CreateEnemyCoin(const XEnemyBase& enemy) {
    const int index = GetNullIndex();
    if (index < 0)
        return nullptr;

    XCoin::TYPE coinType;
    switch (enemy.GetSizeType()) {
    case XEnemyBase::SMALL: coinType = XCoin::SMALL; break;
    case XEnemyBase::KING: coinType = XCoin::MEDIUM; break;
    case XEnemyBase::QUEEN: coinType = XCoin::HEART; break;
    default: return nullptr;
    }

    XCoin* coin = new (std::nothrow) XCoin(game, enemy.GetPos(), coinType);
    coinArray[index] = coin;
    if (coin != nullptr) {
        coin->SetFloorLevel(enemy.GetFloorLevel());
        coin->SetRotationSpeed(kEnemyDropRotationSpeed);
        coin->SetMoveState(XCoin::BOUNCE);
    }
    return coin;
}

void XCoinList::Empty() {
    for (XCoin*& coin : coinArray) {
        delete coin;
        coin = nullptr;
    }
}

void XCoinList::ProcessFrame() {
    int index = 0;
    while (index < 200) {
        XCoin* coin = coinArray[index];
        if (coin == nullptr)
            break;

        coin->ProcessFrame();
        if (coin->GetState() != XCoin::NON) {
            ++index;
            continue;
        }

        delete coin;
        int shiftIndex = index;
        while (shiftIndex < 199) {
            coinArray[shiftIndex] = coinArray[shiftIndex + 1];
            if (coinArray[shiftIndex] == nullptr)
                break;
            ++shiftIndex;
        }
        coinArray[199] = nullptr;
    }
}

void XCoinList::Render() {
    for (XCoin* coin : coinArray) {
        if (coin != nullptr)
            coin->Render();
    }
}

int XCoinList::GetNullIndex() const {
    for (int index = 0; index < 200; ++index) {
        if (coinArray[index] == nullptr)
            return index;
    }
    return -1;
}

XCoin::XCoin(XGameObject* _game, const D3DVECTOR& _pos, TYPE _type)
    : game(_game), type(_type), liveState(NON), moveState(STAY),
      localCounter(0), pos(_pos), yaw(0.0f), floorLevel(-1),
      verticalSpeed(0.0f), radius(0.0f), rotSpeed(0.0f), goldValue(0),
      model(nullptr), shadow(nullptr) {
    float modelScale = 0.0f;
    WORD modelId = 0;

    switch (type) {
    case SMALL:
        modelId = 0x0180;
        modelScale = kCoinModelScaleSmall;
        goldValue = game != nullptr && game->app != nullptr &&
                            game->app->singlePlayer
                        ? 3u
                        : 5u;
        break;
    case MEDIUM:
        modelId = 0x0180;
        modelScale = kCoinModelScaleMedium;
        goldValue = game != nullptr && game->app != nullptr &&
                            game->app->singlePlayer
                        ? 30u
                        : 50u;
        break;
    case HEART:
        modelId = 0x02ac;
        modelScale = kCoinModelScaleMedium;
        goldValue = 0;
        break;
    }

    if (modelId == 0 || game == nullptr || game->app == nullptr)
        return;

    model = CreateCoinModel(game, modelId);
    if (model == nullptr)
        return;

    const D3DVECTOR scale = MakeD3DVector(modelScale, modelScale, modelScale);
    model->SetScale(scale);
    shadow = new (std::nothrow)
        XShadowSimple(game, modelScale * kCoinShadowScaleFactor);
    radius = modelScale * kCoinShadowScaleFactor / kCoinRadiusDivisor;
    rotSpeed = kInitialRotationSpeed;
    yaw = UnitRand() * kFullTurn;
    _UpdateWorldMatrix();
    liveState = NORMAL;
}

XCoin::~XCoin() {
    delete model;
    model = nullptr;
    delete shadow;
    shadow = nullptr;
}

const XCoin::LIVESTATE& XCoin::GetState() const { return liveState; }

void XCoin::SetFloorLevel(int _floorLevel) {
    floorLevel = _floorLevel;
    if (shadow != nullptr)
        shadow->SetFloorLevel(floorLevel);
}

void XCoin::SetRotationSpeed(float _rotationSpeed) {
    rotSpeed = _rotationSpeed;
}

void XCoin::SetMoveState(const MOVESTATE& _moveState) {
    localCounter = 0;
    moveState = _moveState;
}

int XCoin::CollisionCheck_Hero(XHeroBase& hero) {
    if (liveState != NORMAL || hero.GetLiveState() != XHeroBase::NORMAL)
        return 0;

    const D3DVECTOR& heroPos = hero.GetPos();
    const XCollideBox& heroBox = hero.GetCollideBox();
    if (std::fabs(pos.z - heroPos.z) > radius + heroBox.WidthZ() ||
        std::fabs(pos.x - heroPos.x) > radius + heroBox.WidthX())
        return 0;

    const D3DVECTOR collisionCenter = MakeD3DVector(pos.x, pos.y + radius, pos.z);
    if (model == nullptr ||
        !hero.GetModel().CheckCollision_Sphere(collisionCenter, radius))
        return 0;

    if (game != nullptr && game->app != nullptr && game->camera != nullptr) {
        const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x0268, heroPos.z, cameraPos.z);
    }

    if (game != nullptr && game->particleList != nullptr) {
        const D3DVECTOR effectPosition = MakeD3DVector(pos.x, pos.y + radius, pos.z);
        game->particleList->CreateGetCoinEffect(effectPosition);
    }

    if (type == HEART)
        hero.IncreaseLife();
    else
        hero.IncreaseGold(static_cast<int>(goldValue));

    liveState = NON;
    return 1;
}

void XCoin::Render() {
    if (liveState != NORMAL || model == nullptr || game == nullptr ||
        game->camera == nullptr || !game->camera->IsVisible(pos))
        return;

    model->Render();
    if (shadow != nullptr) {
        shadow->SetPosXZ(pos);
        shadow->Render();
    }
}

void XCoin::ProcessFrame() {
    ++localCounter;
    if (liveState != NORMAL)
        return;

    if (moveState == BOUNCE)
        _ProcessFrame_Bounce();

    if (rotSpeed > kRotationLimit)
        rotSpeed -= kRotationDecay;
    yaw = NormaliseAngle(yaw + kRadiansPerDegree * rotSpeed);
    _UpdateWorldMatrix();

    if (game == nullptr)
        return;
    if (game->heroA != nullptr)
        CollisionCheck_Hero(*game->heroA);
    if (game->heroB != nullptr)
        CollisionCheck_Hero(*game->heroB);
}

void XCoin::_ProcessFrame_Bounce() {
    if (localCounter == 1)
        verticalSpeed = kInitialBounceSpeed;

    pos.y += verticalSpeed;
    verticalSpeed -= kGravity;
    if (verticalSpeed < kMaximumFallSpeed)
        verticalSpeed = kMaximumFallSpeed;

    if (floorLevel >= 0) {
        const float floorY = static_cast<float>(floorLevel) * kFloorSpacing;
        if (pos.y < floorY) {
            verticalSpeed = std::fabs(verticalSpeed) * kBounceDamping;

            if (verticalSpeed > kBounceSoundThreshold && game != nullptr &&
                game->app != nullptr && game->camera != nullptr) {
                const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
                game->app->PlaySoundA(0x027b, pos.z, cameraPos.z);
            }

            if (verticalSpeed < kSettleSpeed) {
                pos.y = floorY;
                SetMoveState(STAY);
            }
        }
    }

    if (pos.y < kFallOutY)
        liveState = NON;
}

void XCoin::_UpdateWorldMatrix() {
    if (model == nullptr)
        return;
    model->SetYaw(yaw);
    model->SetPos(pos);
    model->UpdateWorldMatrix();
}
