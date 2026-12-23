#include "recovered_platform.hpp"

#include "recovered_application.hpp"
#include "recovered_camera.hpp"
#include "recovered_map.hpp"
#include "recovered_object3d.hpp"
#include "recovered_services.hpp"

#include <new>

namespace {
constexpr float kPlatformHalfTurn = 1.57079632679f;
constexpr float kPlatformWidth = 40.0f;
constexpr float kPlatformHeight = 18.0f;
constexpr float kElevatorColliderHeight = 200.0f;
constexpr float kPlatformMoveSpeed = 0.35f;
constexpr float kPlatformDropGravity = 0.08f;
constexpr float kPlatformDropTerminalSpeed = -4.0f;
constexpr float kPlatformWaterY = -38.0f;
constexpr float kPlatformFallLimitY = -500.0f;

XHeroBase* PlatformHeroA(XGameObject* game) {
    return reinterpret_cast<XHeroBase*>(game->heroA);
}

XHeroBase* PlatformHeroB(XGameObject* game) {
    return reinterpret_cast<XHeroBase*>(game->heroB);
}

JObject3DX* CreatePlatformModel(XGameObject* game, WORD resourceId,
                                const D3DVECTOR& position) {
    JObject3DX* model = new (std::nothrow)
        JObject3DX(game->app->GetModelList(), resourceId);
    if (model) {
        model->SetYaw(kPlatformHalfTurn);
        model->SetPos(position);
        model->UpdateWorldMatrix();
    }
    return model;
}

XCollideBox* CreatePlatformCollider(XGameObject* game, float height,
                                    const D3DVECTOR& position) {
    XCollideBox* box = new (std::nothrow)
        XCollideBox(game->app, kPlatformWidth, height);
    if (box) {
        box->SetPos(position);
    }
    return box;
}
} // namespace

XPlatformList::XPlatformList(XGameObject* _game)
    : game(_game), lastCollidePlatform(nullptr), lastOID(0) {
    for (XPlatformBase*& platform : array) {
        platform = nullptr;
    }
}

XPlatformList::~XPlatformList() {
    Empty();
}

XPlatformBase* XPlatformList::CreatePlatform(const D3DVECTOR& position,
                                              unsigned char type) {
    const int nullIndex = GetNullIndex();
    if (nullIndex < 0) {
        return nullptr;
    }

    XPlatformBase* platform = nullptr;
    switch (type) {
    case 'A':
        platform = new (std::nothrow)
            XPlatform_Elevator(game, lastOID, position, 0);
        break;
    case 'B':
        platform = new (std::nothrow)
            XPlatform_Elevator(game, lastOID, position, 1);
        break;
    case 'C':
        platform = new (std::nothrow)
            XPlatform_AutoZ(game, lastOID, position);
        break;
    case 'D':
        platform = new (std::nothrow)
            XPlatform_AutoX(game, lastOID, position);
        break;
    case 'E':
        platform = new (std::nothrow)
            XPlatform_RightOnly(game, lastOID, position);
        break;
    case 'F':
        platform = new (std::nothrow)
            XPlatform_Drop(game, lastOID, position);
        break;
    case 'G':
        platform = new (std::nothrow)
            XPlatform_Stay(game, lastOID, position);
        break;
    default:
        break;
    }

    // The original factory consumes an OID even for an unsupported code or a
    // failed allocation, then stores the resulting pointer in the free slot.
    array[nullIndex] = platform;
    ++lastOID;
    return platform;
}

void XPlatformList::Empty() {
    lastCollidePlatform = nullptr;
    for (XPlatformBase*& platform : array) {
        delete platform;
        platform = nullptr;
    }
}

int XPlatformList::CollisionCheck(const D3DVECTOR& position) const {
    for (const XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        if (platform->GetCollideBox().CollisionCheck(position)) {
            return 1;
        }
    }
    return 0;
}

int XPlatformList::CollisionCheckX(float& desiredX,
                                   const XCollideBox& otherBox,
                                   int ignoreY) const {
    int collided = 0;
    for (const XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        collided |= platform->GetCollideBox().CollisionCheckX(
            desiredX, otherBox, ignoreY);
    }
    return collided;
}

int XPlatformList::CollisionCheckZ(float& desiredZ,
                                   const XCollideBox& otherBox,
                                   int ignoreY) const {
    int collided = 0;
    for (const XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        collided |= platform->GetCollideBox().CollisionCheckZ(
            desiredZ, otherBox, ignoreY);
    }
    return collided;
}

int XPlatformList::CollisionCheckY(float& desiredY,
                                   const XCollideBox& otherBox) {
    lastCollidePlatform = nullptr;
    int collided = 0;
    for (XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        const int hit = platform->GetCollideBox().CollisionCheckY(
            desiredY, otherBox);
        if (hit) {
            lastCollidePlatform = platform;
        }
        collided |= hit;
    }
    return collided;
}

int XPlatformList::CollisionCheckX(float& desiredX,
                                   const XPlatformBase& platform) const {
    int collided = 0;
    for (const XPlatformBase* candidate : array) {
        if (!candidate) {
            break;
        }
        if (candidate->GetOID() == platform.GetOID()) {
            continue;
        }
        collided |= candidate->GetCollideBox().CollisionCheckX(
            desiredX, platform.GetCollideBox(), 1);
    }
    return collided;
}

int XPlatformList::CollisionCheckZ(float& desiredZ,
                                   const XPlatformBase& platform) const {
    int collided = 0;
    for (const XPlatformBase* candidate : array) {
        if (!candidate) {
            break;
        }
        if (candidate->GetOID() == platform.GetOID()) {
            continue;
        }
        collided |= candidate->GetCollideBox().CollisionCheckZ(
            desiredZ, platform.GetCollideBox(), 1);
    }
    return collided;
}

XPlatformBase* XPlatformList::GetLastCollidePlatform() const {
    return lastCollidePlatform;
}

void XPlatformList::ProcessFrame() {
    for (XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        platform->ProcessFrame();
    }
}

void XPlatformList::Render() {
    for (XPlatformBase* platform : array) {
        if (!platform) {
            break;
        }
        platform->Render();
    }
}

int XPlatformList::GetNullIndex() const {
    for (int i = 0; i < 35; ++i) {
        if (!array[i]) {
            return i;
        }
    }
    return -1;
}

XPlatformBase::XPlatformBase(XGameObject* _game, int _OID,
                             const D3DVECTOR& _pos)
    : game(_game), OID(_OID), localCounter(0), startPos(_pos), pos(_pos),
      floorLevel(0), moveSpeed(0.0f), heroAAbove(0), heroBAbove(0),
      model(nullptr), collideBox(nullptr),
      shadowOnPlatform(new (std::nothrow) XShadowOnPlatform(_game)) {}

XPlatformBase::~XPlatformBase() {
    delete shadowOnPlatform;
    shadowOnPlatform = nullptr;
    delete model;
    model = nullptr;
    delete collideBox;
    collideBox = nullptr;
}

const int& XPlatformBase::GetOID() const {
    return OID;
}

const int& XPlatformBase::GetFloorLevel() const {
    return floorLevel;
}

const XCollideBox& XPlatformBase::GetCollideBox() const {
    return *collideBox;
}

void XPlatformBase::SetFloorLevel(int value) {
    floorLevel = value;
}

void XPlatformBase::SetHeroAAbove(int value) {
    heroAAbove = value;
}

void XPlatformBase::SetHeroBAbove(int value) {
    heroBAbove = value;
}

void XPlatformBase::Render() {
    if (!game->camera->IsVisible(pos)) {
        return;
    }
    model->Render();
    collideBox->Render();
    shadowOnPlatform->Render();
}

void XPlatformBase::_UpdateWorldMatrix() {
    model->SetPos(pos);
    model->UpdateWorldMatrix();
}

void XPlatformBase::_UpdatePosX(float& desiredX, int& collideWithMap) {
    collideWithMap = game->map->CollisionCheckX_Floor(
        desiredX, *collideBox, floorLevel);
    game->platformList->CollisionCheckX(desiredX, *this);
    game->staticObjList->CollisionCheckX(desiredX, *collideBox, 1);
    PlatformHeroA(game)->CollisionCheckX(desiredX, *collideBox);
    PlatformHeroB(game)->CollisionCheckX(desiredX, *collideBox);
    _SetPosX(desiredX);
}

void XPlatformBase::_UpdatePosZ(float& desiredZ, int& collideWithMap) {
    collideWithMap = game->map->CollisionCheckZ_Floor(
        desiredZ, *collideBox, floorLevel);
    game->platformList->CollisionCheckZ(desiredZ, *this);
    game->staticObjList->CollisionCheckZ(desiredZ, *collideBox, 1);
    PlatformHeroA(game)->CollisionCheckZ(desiredZ, *collideBox);
    PlatformHeroB(game)->CollisionCheckZ(desiredZ, *collideBox);
    _SetPosZ(desiredZ);
}

void XPlatformBase::_SetPosX(const float& x) {
    pos.x = x;
    collideBox->SetPosX(pos.x);
}

void XPlatformBase::_SetPosZ(const float& z) {
    pos.z = z;
    collideBox->SetPosZ(pos.z);
}

void XPlatformBase::_SetPosY(const float& y) {
    pos.y = y;
    collideBox->SetPosY(pos.y);
}

void XPlatformBase::_CollisionCheckY_Hero() {
    XHeroBase* heroA = PlatformHeroA(game);
    XHeroBase* heroB = PlatformHeroB(game);

    if (heroA->GetLiveState() == XHeroBase::NORMAL) {
        float desiredA = heroA->GetPos().y;
        if (collideBox->CollisionCheckY(desiredA, heroA->GetCollideBox())) {
            heroA->SetPosY(desiredA);
            float desiredB = heroB->GetPos().y;
            if (heroA->GetCollideBox().CollisionCheckY(
                    desiredB, heroB->GetCollideBox())) {
                heroB->SetPosY(desiredB);
            }
        }
    }

    if (heroB->GetLiveState() == XHeroBase::NORMAL) {
        float desiredB = heroB->GetPos().y;
        if (collideBox->CollisionCheckY(desiredB, heroB->GetCollideBox())) {
            heroB->SetPosY(desiredB);
            float desiredA = heroA->GetPos().y;
            if (heroB->GetCollideBox().CollisionCheckY(
                    desiredA, heroA->GetCollideBox())) {
                heroA->SetPosY(desiredA);
            }
        }
    }
}

void XPlatformBase::_PushHeroX(const float& amount) {
    if (heroAAbove) {
        PlatformHeroA(game)->IncreasePushX(amount);
    }
    if (heroBAbove) {
        PlatformHeroB(game)->IncreasePushX(amount);
    }
}

void XPlatformBase::_PushHeroZ(const float& amount) {
    if (heroAAbove) {
        PlatformHeroA(game)->IncreasePushZ(amount);
    }
    if (heroBAbove) {
        PlatformHeroB(game)->IncreasePushZ(amount);
    }
}

void XPlatformBase::_PushHeroY(const float& amount) {
    XHeroBase* heroA = PlatformHeroA(game);
    XHeroBase* heroB = PlatformHeroB(game);
    if (heroAAbove) {
        heroA->IncreasePushY(amount);
        if (heroA->HeroAbove()) {
            heroB->IncreasePushY(amount);
        }
    }
    if (heroBAbove) {
        heroB->IncreasePushY(amount);
        if (heroB->HeroAbove()) {
            heroA->IncreasePushY(amount);
        }
    }
}

XPlatform_Elevator::XPlatform_Elevator(XGameObject* _game, int _OID,
                                       const D3DVECTOR& _pos, int _upOnly)
    : XPlatformBase(_game, _OID, _pos), moveState(NON), baseModel(nullptr),
      upOnly(_upOnly), verticalSpeed(0.0f), minPosY(0.0f) {
    const WORD platformResource = upOnly ? 0x275 : 0x181;
    const WORD baseResource = upOnly ? 0x274 : 0x182;
    model = CreatePlatformModel(game, platformResource, startPos);
    baseModel = CreatePlatformModel(game, baseResource, startPos);
    collideBox = CreatePlatformCollider(game, kElevatorColliderHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);

    minPosY = pos.y - 170.0f;
    _SetPosY(minPosY);
    _UpdateWorldMatrix();
    moveState = WAIT;
}

XPlatform_Elevator::~XPlatform_Elevator() {
    delete baseModel;
    baseModel = nullptr;
}

void XPlatform_Elevator::Render() {
    if (!game->camera->IsVisible(pos)) {
        return;
    }
    XPlatformBase::Render();
    baseModel->Render();
}

void XPlatform_Elevator::ProcessFrame() {
    ++localCounter;
    switch (moveState) {
    case WAIT:
        _ProcessFrame_Wait();
        break;
    case MOVEUP:
        _ProcessFrame_MoveUp();
        break;
    case MOVEDOWN:
        _ProcessFrame_MoveDown();
        break;
    default:
        break;
    }
    _UpdateWorldMatrix();
    heroAAbove = 0;
    heroBAbove = 0;
}

void XPlatform_Elevator::_ProcessFrame_Wait() {
    if (heroAAbove || heroBAbove) {
        localCounter = 0;
        moveState = MOVEUP;
    }
}

void XPlatform_Elevator::_ProcessFrame_MoveUp() {
    float desiredY = pos.y + 0.5f;
    const bool reachedTop = desiredY > startPos.y;
    if (reachedTop) {
        desiredY = startPos.y;
    } else if ((localCounter % 20) == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x273, pos.z, lookAt.z);
    }

    _SetPosY(desiredY);
    _CollisionCheckY_Hero();

    if (reachedTop || (desiredY <= startPos.y &&
                       !heroAAbove && !heroBAbove)) {
        localCounter = 0;
        moveState = upOnly ? WAIT : MOVEDOWN;
    }
}

void XPlatform_Elevator::_ProcessFrame_MoveDown() {
    if (localCounter == 1) {
        verticalSpeed = 0.0f;
    }
    verticalSpeed -= kPlatformDropGravity;
    if (verticalSpeed < kPlatformDropTerminalSpeed) {
        verticalSpeed = kPlatformDropTerminalSpeed;
    }

    const float desiredY = pos.y + verticalSpeed;
    if (minPosY > desiredY) {
        verticalSpeed = minPosY - pos.y;
    }
    _SetPosY(pos.y + verticalSpeed);
    _PushHeroY(verticalSpeed);

    if (minPosY > desiredY) {
        localCounter = 0;
        moveState = WAIT;
    }
}

XPlatform_AutoZ::XPlatform_AutoZ(XGameObject* _game, int _OID,
                                 const D3DVECTOR& _pos)
    : XPlatformBase(_game, _OID, _pos), increasingPos(1) {
    model = CreatePlatformModel(game, 0x183, startPos);
    collideBox = CreatePlatformCollider(game, kPlatformHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);
    moveSpeed = static_cast<float>(game->app->GetLevelStatus().currentWorld) *
                    0.05f +
                kPlatformMoveSpeed;
}

XPlatform_AutoZ::~XPlatform_AutoZ() = default;

void XPlatform_AutoZ::ProcessFrame() {
    ++localCounter;
    const float previousZ = pos.z;
    float desiredZ = pos.z + (increasingPos ? moveSpeed : -moveSpeed);
    int collideWithMap = 0;
    _UpdatePosZ(desiredZ, collideWithMap);
    if (collideWithMap) {
        increasingPos = !increasingPos;
    }
    const float deltaZ = pos.z - previousZ;
    _PushHeroZ(deltaZ);
    _UpdateWorldMatrix();
    heroAAbove = 0;
    heroBAbove = 0;
}

XPlatform_AutoX::XPlatform_AutoX(XGameObject* _game, int _OID,
                                 const D3DVECTOR& _pos)
    : XPlatformBase(_game, _OID, _pos), increasingPos(1) {
    model = CreatePlatformModel(game, 0x183, startPos);
    collideBox = CreatePlatformCollider(game, kPlatformHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);
    moveSpeed = kPlatformMoveSpeed;
}

XPlatform_AutoX::~XPlatform_AutoX() = default;

void XPlatform_AutoX::ProcessFrame() {
    ++localCounter;
    const float previousX = pos.x;
    float desiredX = pos.x + (increasingPos ? moveSpeed : -moveSpeed);
    int collideWithMap = 0;
    _UpdatePosX(desiredX, collideWithMap);
    if (collideWithMap) {
        increasingPos = !increasingPos;
    }
    const float deltaX = pos.x - previousX;
    _PushHeroX(deltaX);
    _UpdateWorldMatrix();
    heroAAbove = 0;
    heroBAbove = 0;
}

XPlatform_RightOnly::XPlatform_RightOnly(XGameObject* _game, int _OID,
                                         const D3DVECTOR& _pos)
    : XPlatformBase(_game, _OID, _pos), moveState(NON) {
    model = CreatePlatformModel(game, 0x183, startPos);
    collideBox = CreatePlatformCollider(game, kPlatformHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);
    moveSpeed = static_cast<float>(game->app->GetLevelStatus().currentWorld) *
                    0.1f +
                kPlatformMoveSpeed;
    moveState = WAIT;
}

XPlatform_RightOnly::~XPlatform_RightOnly() = default;

void XPlatform_RightOnly::ProcessFrame() {
    ++localCounter;
    if (moveState == WAIT) {
        if (heroAAbove || heroBAbove) {
            localCounter = 0;
            moveState = MOVE;
        }
    } else if (moveState == MOVE) {
        const float previousZ = pos.z;
        float desiredZ = pos.z + moveSpeed;
        int collideWithMap = 0;
        _UpdatePosZ(desiredZ, collideWithMap);
        const float deltaZ = pos.z - previousZ;
        _PushHeroZ(deltaZ);
        _UpdateWorldMatrix();
        if (collideWithMap) {
            localCounter = 0;
            moveState = STOP;
        }
    }
    heroAAbove = 0;
    heroBAbove = 0;
}

XPlatform_Drop::XPlatform_Drop(XGameObject* _game, int _OID,
                               const D3DVECTOR& _pos)
    : XPlatformBase(_game, _OID, _pos), moveState(NON), verticalSpeed(0.0f) {
    model = CreatePlatformModel(game, 0x183, startPos);
    collideBox = CreatePlatformCollider(game, kPlatformHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);
    moveState = WAIT;
}

XPlatform_Drop::~XPlatform_Drop() = default;

void XPlatform_Drop::ProcessFrame() {
    ++localCounter;
    if (moveState == WAIT) {
        if (heroAAbove || heroBAbove) {
            localCounter = 0;
            moveState = DROP;
        }
    } else if (moveState == DROP && localCounter > 20) {
        const float previousY = pos.y;
        if (!(game->map->UseWater() && pos.y < kPlatformWaterY)) {
            verticalSpeed -= kPlatformDropGravity;
            if (verticalSpeed < kPlatformDropTerminalSpeed) {
                verticalSpeed = kPlatformDropTerminalSpeed;
            }
        }

        const D3DVECTOR previousPosition = pos;
        const float desiredY = pos.y + verticalSpeed;
        _SetPosY(desiredY);
        _PushHeroY(verticalSpeed);
        _UpdateWorldMatrix();

        if (game->map->UseWater()) {
            const bool wasAboveWater = previousY > kPlatformWaterY;
            const bool isAboveWater = pos.y > kPlatformWaterY;
            if (wasAboveWater != isAboveWater) {
                D3DVECTOR wavePosition = previousPosition;
                wavePosition.y = kPlatformWaterY;
                game->particleList->CreateWaterWave(wavePosition, 0, 1);
            }
        }

        if (pos.y < kPlatformFallLimitY) {
            localCounter = 0;
            moveState = NON;
        }
    }
    heroAAbove = 0;
    heroBAbove = 0;
}

XPlatform_Stay::XPlatform_Stay(XGameObject* _game, int _OID,
                               const D3DVECTOR& _pos)
    : XPlatformBase(_game, _OID, _pos) {
    model = CreatePlatformModel(game, 0x183, startPos);
    collideBox = CreatePlatformCollider(game, kPlatformHeight, startPos);
    shadowOnPlatform->SetPlatformBoxPtr(collideBox);
}

XPlatform_Stay::~XPlatform_Stay() = default;

void XPlatform_Stay::ProcessFrame() {
    heroAAbove = 0;
    heroBAbove = 0;
}
