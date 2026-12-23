#include "recovered_map_object.hpp"

#include "recovered_camera.hpp"
#include "recovered_collidebox.hpp"
#include "recovered_services.hpp"

XStaticObjList::XStaticObjList(XGameObject* _game)
    : game(_game), array{} {}

XStaticObjList::~XStaticObjList() {
    Empty();
}

void XStaticObjList::Empty() {
    for (int i = 0; i < 150; ++i) {
        if (array[i] != nullptr) {
            delete array[i];
            array[i] = nullptr;
        }
    }
}

int XStaticObjList::CollisionCheck(const D3DVECTOR& position) const {
    for (int i = 0; i < 150; ++i) {
        XStaticObjBase* object = array[i];
        if (object == nullptr)
            break;
        if (object->Enabled() && object->GetCollideBox().CollisionCheck(position))
            return 1;
    }
    return 0;
}

int XStaticObjList::CollisionCheck_Fire(const D3DVECTOR& position) const {
    for (int i = 0; i < 150; ++i) {
        XStaticObjBase* object = array[i];
        if (object == nullptr)
            break;
        if (object->Enabled() && object->BlockFire() &&
            object->GetCollideBox().CollisionCheck(position))
            return 1;
    }
    return 0;
}

int XStaticObjList::CollisionCheckX(float& desiredX,
                                    const XCollideBox& otherBox,
                                    int ignoreY) const {
    int collision = 0;
    for (int i = 0; i < 150; ++i) {
        XStaticObjBase* object = array[i];
        if (object == nullptr)
            break;
        if (object->Enabled())
            collision |= object->GetCollideBox().CollisionCheckX(
                desiredX, otherBox, ignoreY);
    }
    return collision;
}

int XStaticObjList::CollisionCheckZ(float& desiredZ,
                                    const XCollideBox& otherBox,
                                    int ignoreY) const {
    int collision = 0;
    for (int i = 0; i < 150; ++i) {
        XStaticObjBase* object = array[i];
        if (object == nullptr)
            break;
        if (object->Enabled())
            collision |= object->GetCollideBox().CollisionCheckZ(
                desiredZ, otherBox, ignoreY);
    }
    return collision;
}

int XStaticObjList::CollisionCheckY(float& desiredY,
                                    const XCollideBox& otherBox) const {
    int collision = 0;
    for (int i = 0; i < 150; ++i) {
        XStaticObjBase* object = array[i];
        if (object == nullptr)
            break;
        if (object->Enabled())
            collision |= object->GetCollideBox().CollisionCheckY(
                desiredY, otherBox);
    }
    return collision;
}

void XStaticObjList::ProcessFrame() {
    for (int i = 0; i < 150; ++i) {
        if (array[i] == nullptr)
            break;
        array[i]->ProcessFrame();
    }
}

void XStaticObjList::Render() {
    for (int i = 0; i < 150; ++i) {
        if (array[i] == nullptr)
            break;
        array[i]->Render();
    }
}

int XStaticObjList::GetNullIndex() const {
    for (int i = 0; i < 150; ++i) {
        if (array[i] == nullptr)
            return i;
    }
    return -1;
}

XStaticObjBase::XStaticObjBase(XGameObject* _game,
                               const D3DVECTOR& _position)
    : game(_game), enabled(1), blockFire(1), localCounter(0), pos(_position),
      yaw(0.0f), pitch(0.0f), floorLevel(0), model(nullptr), shadow(nullptr),
      collideBox(nullptr) {}

XStaticObjBase::~XStaticObjBase() {
    delete model;
    model = nullptr;
    delete shadow;
    shadow = nullptr;
    delete collideBox;
    collideBox = nullptr;
}

const XCollideBox& XStaticObjBase::GetCollideBox() const {
    return *collideBox;
}

int XStaticObjBase::Enabled() const {
    return enabled;
}

int XStaticObjBase::BlockFire() const {
    return blockFire;
}

void XStaticObjBase::SetEnabled(int _enabled) {
    enabled = _enabled;
}

void XStaticObjBase::SetBlockFire(int _blockFire) {
    blockFire = _blockFire;
}

void XStaticObjBase::SetFloorLevel(int _floorLevel) {
    floorLevel = _floorLevel;
    if (shadow != nullptr)
        shadow->SetFloorLevel(floorLevel);
}

void XStaticObjBase::CreateExtraCollideBox() {}

void XStaticObjBase::Render() {
    if (!enabled)
        return;
    if (!game->camera->IsVisible(pos))
        return;
    if (model != nullptr)
        model->Render();
    if (shadow != nullptr)
        shadow->Render();
    collideBox->Render();
}

void XStaticObjBase::ProcessFrame() {
    ++localCounter;
}
