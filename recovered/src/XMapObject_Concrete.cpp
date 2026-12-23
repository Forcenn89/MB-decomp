#include "recovered_map_object.hpp"

#include "recovered_camera.hpp"
#include "recovered_collidebox.hpp"
#include "recovered_object3d.hpp"
#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979323846f;

JObject3DX* MakeModel(XGameObject* game, WORD resourceId,
                     const D3DVECTOR& position, float yaw = 0.0f) {
    JObject3DX* result = new JObject3DX(game->app->GetModelList(), resourceId);
    if (result != nullptr) {
        result->SetYaw(yaw);
        result->SetPos(position);
        result->UpdateWorldMatrix();
    }
    return result;
}

XShadowSimple* MakeShadow(XGameObject* game, float scale,
                          const D3DVECTOR& position, bool keepHeight = false) {
    XShadowSimple* result = new XShadowSimple(game, scale);
    if (result != nullptr) {
        if (keepHeight)
            result->SetPos(position);
        else
            result->SetPosXZ(position);
    }
    return result;
}

XCollideBox* MakeBox(XGameObject* game, const D3DVECTOR& position,
                     float width, float height) {
    XCollideBox* result = new XCollideBox(game->app, width, height);
    if (result != nullptr)
        result->SetPos(position);
    return result;
}

XCollideBox* MakeBox(XGameObject* game, const D3DVECTOR& position,
                     const D3DVECTOR& size) {
    XCollideBox* result = new XCollideBox(game->app, size);
    if (result != nullptr)
        result->SetPos(position);
    return result;
}

D3DVECTOR Offset(const D3DVECTOR& position, float x, float y, float z) {
    D3DVECTOR result = position;
    result.x += x;
    result.y += y;
    result.z += z;
    return result;
}

void AddFenceBox(XGameObject* game, const D3DVECTOR& position) {
    if (game->staticObjList != nullptr) {
        const D3DVECTOR size = {10.0f, 100.0f, 30.0f};
        game->staticObjList->CreateCollideBox(position, size);
    }
}

float ApproxDistanceTo(const D3DVECTOR& first, const D3DVECTOR& second) {
    return ApproxDistance(first, second);
}

} // namespace

XStaticObjBase* XStaticObjList::CreateObject(const D3DVECTOR& position,
                                            unsigned char type) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;

    XStaticObjBase* object = nullptr;
    switch (type) {
    case 'H': object = new XStaticObj_Cannon(game, position, 4); break;
    case 'I': object = new XStaticObj_Cannon(game, position, 0); break;
    case 'J': object = new XStaticObj_Cannon(game, position, 2); break;
    case 'K': object = new XStaticObj_CannonR(game, position); break;
    case 'M': object = new XStaticObj_PotLarge(game, position); break;
    case 'N': object = new XStaticObj_Pot(game, position); break;
    case 'O': object = new XStaticObj_Barrel(game, position); break;
    case 'P': object = new XStaticObj_Pillar(game, position); break;
    case 'Q': object = new XStaticObj_PillarSmall(game, position); break;
    case 'R': object = new XStaticObj_RocketLauncher(game, position); break;
    case 'S': object = new XStaticObj_Shop(game, position); break;
    case 'T': object = new XStaticObj_Tree(game, position); break;
    case 'U': object = new XStaticObj_Plant(game, position); break;
    default: return nullptr;
    }

    array[slot] = object;
    if (object != nullptr)
        object->CreateExtraCollideBox();
    return object;
}

XStaticObjBase* XStaticObjList::CreateFence(const D3DVECTOR& position,
                                           unsigned char type) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;

    XStaticObj_Fence::FENCETYPE fenceType;
    if (type == 'X')
        fenceType = XStaticObj_Fence::X_AXIS;
    else if (type == 'Z')
        fenceType = XStaticObj_Fence::Z_AXIS;
    else if (type >= '1' && type <= '8')
        fenceType = static_cast<XStaticObj_Fence::FENCETYPE>(type - '1' + 2);
    else
        return nullptr;

    XStaticObjBase* object = new XStaticObj_Fence(game, position, fenceType);
    array[slot] = object;
    if (object != nullptr)
        object->CreateExtraCollideBox();
    return object;
}

XStaticObjBase* XStaticObjList::CreateCollideBox(const D3DVECTOR& position,
                                                float width, float height) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;
    array[slot] = new XStaticObj_CollideBox(game, position, width, height);
    return array[slot];
}

XStaticObjBase* XStaticObjList::CreateCollideBox(const D3DVECTOR& position,
                                                const D3DVECTOR& size) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;
    array[slot] = new XStaticObj_CollideBox(game, position, size);
    return array[slot];
}

XStaticObj_GenieLamp* XStaticObjList::CreateGenieLamp(
    const D3DVECTOR& position) {
    const int slot = GetNullIndex();
    if (slot < 0)
        return nullptr;
    XStaticObj_GenieLamp* lamp = new XStaticObj_GenieLamp(game, position);
    array[slot] = lamp;
    return lamp;
}

XStaticObj_CollideBox::XStaticObj_CollideBox(XGameObject* _game,
                                             const D3DVECTOR& _position,
                                             float width, float height)
    : XStaticObjBase(_game, _position) {
    collideBox = MakeBox(_game, _position, width, height);
}

XStaticObj_CollideBox::XStaticObj_CollideBox(XGameObject* _game,
                                             const D3DVECTOR& _position,
                                             const D3DVECTOR& size)
    : XStaticObjBase(_game, _position) {
    collideBox = MakeBox(_game, _position, size);
}

XStaticObj_CollideBox::~XStaticObj_CollideBox() = default;

XStaticObj_PotLarge::XStaticObj_PotLarge(XGameObject* _game,
                                         const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01d4, _position);
    shadow = MakeShadow(_game, 40.0f, _position);
    collideBox = MakeBox(_game, _position, 32.0f, 35.0f);
}

XStaticObj_PotLarge::~XStaticObj_PotLarge() = default;

void XStaticObj_PotLarge::CreateExtraCollideBox() {
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(pos, 17.0f, 80.0f);
}

XStaticObj_Pot::XStaticObj_Pot(XGameObject* _game,
                               const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01d5, _position);
    shadow = MakeShadow(_game, 38.0f, _position);
    collideBox = MakeBox(_game, _position, 30.0f, 40.0f);
}

XStaticObj_Pot::~XStaticObj_Pot() = default;

XStaticObj_Barrel::XStaticObj_Barrel(XGameObject* _game,
                                     const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01f6, _position);
    shadow = MakeShadow(_game, 37.0f, _position);
    collideBox = MakeBox(_game, _position, 27.0f, 37.0f);
}

XStaticObj_Barrel::~XStaticObj_Barrel() = default;

XStaticObj_Pillar::XStaticObj_Pillar(XGameObject* _game,
                                     const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    WORD modelResource;
    float width;
    float height;
    if (_position.z >= 0.0f) {
        if (_game->app->GetLevelStatus().currentWorld == 2) {
            modelResource = 0x0292;
            width = 27.0f;
            height = 165.0f;
        } else {
            modelResource = 0x0170;
            width = 27.0f;
            height = 146.5f;
        }
    } else {
        modelResource = 0x01ef;
        width = 27.0f;
        height = 180.0f;
    }

    pos.y = -38.0f;
    model = MakeModel(_game, modelResource, pos);
    collideBox = MakeBox(_game, pos, width, height);
}

XStaticObj_Pillar::~XStaticObj_Pillar() = default;

XStaticObj_PillarSmall::XStaticObj_PillarSmall(
    XGameObject* _game, const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01db, _position);
    collideBox = MakeBox(_game, _position, 20.0f, 33.0f);
}

XStaticObj_PillarSmall::~XStaticObj_PillarSmall() = default;

XStaticObj_Tree::XStaticObj_Tree(XGameObject* _game,
                                 const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01d6, _position, -kPi * 0.5f);
    collideBox = MakeBox(_game, _position, 35.0f, 5.0f);
}

XStaticObj_Tree::~XStaticObj_Tree() = default;

void XStaticObj_Tree::CreateExtraCollideBox() {
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(pos, 12.0f, 134.4f);
}

XStaticObj_Plant::XStaticObj_Plant(XGameObject* _game,
                                   const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x01d7, _position, -kPi * 0.5f);
    shadow = MakeShadow(_game, 28.0f, _position);
    collideBox = MakeBox(_game, _position, 24.0f, 20.0f);
}

XStaticObj_Plant::~XStaticObj_Plant() = default;

XStaticObj_Cannon::XStaticObj_Cannon(XGameObject* _game,
                                     const D3DVECTOR& _position, int _dir)
    : XStaticObjBase(_game, _position), dir(_dir), pitch(0.0f) {
    model = MakeModel(_game, 0x018c, _position,
                      static_cast<float>(_dir) * (kPi * 0.25f));
    shadow = MakeShadow(_game, 38.0f, _position);
    collideBox = MakeBox(_game, _position, 33.0f, 34.0f);
}

XStaticObj_Cannon::~XStaticObj_Cannon() = default;

void XStaticObj_Cannon::ProcessFrame() {
    XStaticObjBase::ProcessFrame();
    if (localCounter % 550 == 0) {
        D3DVECTOR firingPosition = Offset(pos, 0.0f, 21.0f, 0.0f);
        const XLevelStatus& level = game->app->GetLevelStatus();
        if (level.currentWorld <= 1) {
            game->bulletList->CreateCannonRBall(
                firingPosition, static_cast<float>(dir) * (kPi * 0.25f));
        } else {
            game->bulletList->CreateCannonBall(firingPosition, dir);
        }
        pitch = -0.13962634f;

        const D3DVECTOR& cameraTarget = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x0262, pos.z, cameraTarget.z);
    } else {
        pitch = MakeAngleCloseTo_Constant(pitch, 0.0f,
                                          0.00261799386f);
    }
    if (model != nullptr) {
        model->SetPitch(pitch);
        model->UpdateWorldMatrix();
    }
}

XStaticObj_CannonR::XStaticObj_CannonR(XGameObject* _game,
                                       const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position), moveState(ROTATE),
      yaw(kPi * 0.5f), pitch(0.0f), base(nullptr) {
    model = MakeModel(_game, 0x01f4, _position, yaw);
    shadow = MakeShadow(_game, 38.0f, _position);
    collideBox = MakeBox(_game, _position, 32.0f, 22.0f);
    if (collideBox != nullptr)
        collideBox->SetPos(Offset(_position, 0.0f, 15.0f, 0.0f));
    base = MakeModel(_game, 0x01f3, _position);
}

XStaticObj_CannonR::~XStaticObj_CannonR() {
    delete base;
    base = nullptr;
}

void XStaticObj_CannonR::CreateExtraCollideBox() {
    if (game->staticObjList != nullptr)
        game->staticObjList->CreateCollideBox(pos, 18.0f, 40.0f);
}

void XStaticObj_CannonR::Render() {
    if (!enabled || !game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (base != nullptr)
        base->Render();
    if (shadow != nullptr)
        shadow->Render();
    if (collideBox != nullptr)
        collideBox->Render();
}

void XStaticObj_CannonR::ProcessFrame() {
    XStaticObjBase::ProcessFrame();
    if (moveState == ROTATE) {
        const float desiredYaw = game->FindDirToCloserHero(pos);
        yaw = MakeAngleCloseTo_Constant(yaw, desiredYaw,
                                        0.0104719754f);
        if (localCounter >= 430) {
            localCounter = 0;
            moveState = FIRE;
        }
    } else if (moveState == FIRE) {
        if (localCounter == 60) {
            const D3DVECTOR firingPosition = Offset(
                pos, std::sin(yaw) * 5.0f, 40.0f,
                std::cos(yaw) * 5.0f);
            game->bulletList->CreateCannonRBall(firingPosition, yaw);
            pitch = -0.13962634f;
            const D3DVECTOR& cameraTarget = game->camera->GetLookAtPos();
            game->app->PlaySoundA(0x0262, pos.z, cameraTarget.z);
        }
        if (localCounter >= 120) {
            localCounter = 0;
            moveState = ROTATE;
        }
    }

    pitch = MakeAngleCloseTo_Constant(pitch, 0.0f,
                                      0.00261799386f);
    if (model != nullptr) {
        model->SetYaw(yaw);
        model->SetPitch(pitch);
        model->UpdateWorldMatrix();
    }
}

XStaticObj_RocketLauncher::XStaticObj_RocketLauncher(
    XGameObject* _game, const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position) {
    model = MakeModel(_game, 0x0197, _position);
    collideBox = MakeBox(_game, _position, 34.0f, 40.0f);
}

XStaticObj_RocketLauncher::~XStaticObj_RocketLauncher() = default;

void XStaticObj_RocketLauncher::ProcessFrame() {
    XStaticObjBase::ProcessFrame();
    if (localCounter % 1000 == 0)
        game->bulletList->CreateRocket(pos);
}

XStaticObj_Shop::XStaticObj_Shop(XGameObject* _game,
                                 const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position), logo(nullptr), checkPos(_position),
      heroAFinished(0), heroBFinished(0) {
    model = MakeModel(_game, 0x01ab, _position, kPi * 0.5f);
    const D3DVECTOR collisionSize = {112.0f, 100.0f, 120.0f};
    collideBox = MakeBox(_game, _position, collisionSize);

    logo = new JObject3D_Rect(_game->app, 84.0f, 36.96f);
    if (logo != nullptr) {
        logo->SetTexture(0x01ac);
        logo->UsePerspective(1);
        logo->SetFilterState(JObject3D::FILTER_LINEAR);
        logo->Rotate(JAXIS_Y, -kPi * 0.5f);
        logo->Rotate(JAXIS_Z, -kPi * 0.5f);
        logo->Shift(Offset(_position, 56.0f, 127.4f, 0.0f));
        logo->Shift(_position);
    }
    checkPos.x += 60.0f;
}

XStaticObj_Shop::~XStaticObj_Shop() {
    delete logo;
    logo = nullptr;
}

void XStaticObj_Shop::ProcessFrame() {
    XStaticObjBase::ProcessFrame();

    // The PDB records XHeroA and XHeroB as single-inheritance XHeroBase
    // subclasses at offset zero; their full declarations are in unrecovered modules.
    XHeroBase* heroes[2] = {
        reinterpret_cast<XHeroBase*>(game->heroA),
        reinterpret_cast<XHeroBase*>(game->heroB)
    };
    int* started[2] = {&heroAFinished, &heroBFinished};
    for (int i = 0; i != 2; ++i) {
        XHeroBase* hero = heroes[i];
        if (hero == nullptr)
            continue;
        if (*started[i] == 0) {
            if (hero->GetLiveState() == XHeroBase::NORMAL &&
                ApproxDistanceTo(checkPos, hero->GetPos()) < 30.0f) {
                game->shop->Start(hero);
                *started[i] = 1;
            }
        } else if (ApproxDistanceTo(checkPos, hero->GetPos()) > 22.0f) {
            *started[i] = 0;
        }
    }
}

void XStaticObj_Shop::Render() {
    if (!game->camera->IsVisible(pos))
        return;
    XStaticObjBase::Render();
    if (logo != nullptr)
        logo->Render();
}

XStaticObj_Fence::XStaticObj_Fence(XGameObject* _game,
                                   const D3DVECTOR& _position,
                                   FENCETYPE _type)
    : XStaticObjBase(_game, _position), type(_type) {
    static const WORD modelIds[10] = {
        0x01d9, 0x01d9, 0x01d8, 0x01d8, 0x01d8,
        0x01d8, 0x0205, 0x0205, 0x0205, 0x0205
    };
    static const float yaws[10] = {
        0.0f, -kPi * 0.5f, kPi * 0.5f, kPi, 0.0f,
        -kPi * 0.5f, 0.0f, kPi * 0.5f, -kPi * 0.5f, kPi
    };
    const int index = static_cast<int>(_type);
    if (index < 0 || index >= 10)
        return;

    model = MakeModel(_game, modelIds[index], _position, yaws[index]);
    if (_type == X_AXIS) {
        const D3DVECTOR size = {40.0f, 100.0f, 10.0f};
        collideBox = MakeBox(_game, _position, size);
    } else if (_type == Z_AXIS) {
        const D3DVECTOR size = {10.0f, 100.0f, 40.0f};
        collideBox = MakeBox(_game, _position, size);
    } else {
        const D3DVECTOR size = {30.0f, 100.0f, 10.0f};
        collideBox = MakeBox(_game, _position, size);
    }
}

XStaticObj_Fence::~XStaticObj_Fence() = default;

void XStaticObj_Fence::CreateExtraCollideBox() {
    D3DVECTOR extra = pos;
    switch (type) {
    case CORNER1:
        extra.z -= 10.0f;
        AddFenceBox(game, extra);
        break;
    case CORNER2:
        extra.z += 10.0f;
        AddFenceBox(game, extra);
        break;
    case CORNER3:
        extra.z -= 10.0f;
        AddFenceBox(game, extra);
        break;
    case CORNER4:
        extra.z += 10.0f;
        AddFenceBox(game, extra);
        break;
    case CROSS1:
        extra.z -= 10.0f;
        AddFenceBox(game, extra);
        extra.x += 10.0f;
        AddFenceBox(game, extra);
        break;
    case CROSS2:
        extra.z += 10.0f;
        AddFenceBox(game, extra);
        extra.z -= 10.0f;
        AddFenceBox(game, extra);
        break;
    case CROSS3:
        extra.z -= 10.0f;
        AddFenceBox(game, extra);
        extra.z += 10.0f;
        AddFenceBox(game, extra);
        break;
    case CROSS4:
        extra.z += 10.0f;
        AddFenceBox(game, extra);
        extra.x -= 10.0f;
        AddFenceBox(game, extra);
        break;
    default:
        break;
    }
    if (type == CROSS4 && model != nullptr) {
        model->SetPos(pos);
        model->UpdateWorldMatrix();
    }
}

XStaticObj_GenieLamp::XStaticObj_GenieLamp(
    XGameObject* _game, const D3DVECTOR& _position)
    : XStaticObjBase(_game, _position), moveState(NORMAL),
      holePos{0.0f, 0.0f, 0.0f} {
    model = MakeModel(_game, 0x01ea, _position, kPi);
    shadow = MakeShadow(_game, 36.0f, _position, true);
    collideBox = MakeBox(_game, _position, 15.0f, 24.0f);
    holePos = Offset(_position, 0.0f, 28.0f, -15.0f);
}

XStaticObj_GenieLamp::~XStaticObj_GenieLamp() = default;

void XStaticObj_GenieLamp::ProcessFrame() {
    XStaticObjBase::ProcessFrame();
    if (moveState != SHAKE)
        return;

    const float phase = (static_cast<float>(localCounter) / 500.0f) *
                        120.0f * kPi;
    if (model != nullptr) {
        model->SetPitch(std::sin(phase) * 0.06981317f);
        model->UpdateWorldMatrix();
    }
    if ((localCounter % 16) == 0 && game->particleList != nullptr)
        game->particleList->CreateLampSteam(holePos);
    if (localCounter >= 500) {
        localCounter = 0;
        moveState = NORMAL;
    }
}

XStaticObj_GenieLamp::MOVESTATE XStaticObj_GenieLamp::GetMoveState() const {
    return moveState;
}

const D3DVECTOR& XStaticObj_GenieLamp::GetHolePos() const {
    return holePos;
}

void XStaticObj_GenieLamp::StartShaking() {
    localCounter = 0;
    moveState = SHAKE;
}

