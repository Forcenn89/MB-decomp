#include "recovered_collidebox.hpp"

#include <cmath>
#include <utility>

namespace {
enum class Axis { X, Y, Z };

void DestroyJObject3DX(JObject3DX* object) {
#if defined(_MSC_VER) && defined(_M_IX86)
    using ScalarDeletingDestructor = void* (__thiscall *)(void*, unsigned int);
#elif (defined(__GNUC__) || defined(__clang__)) && defined(__i386__)
    using ScalarDeletingDestructor =
        void* (__attribute__((thiscall)) *)(void*, unsigned int);
#else
    using ScalarDeletingDestructor = void* (*)(void*, unsigned int);
#endif
    void** vtable = *reinterpret_cast<void***>(object);
    const auto deletingDestructor =
        reinterpret_cast<ScalarDeletingDestructor>(vtable[0]);
    deletingDestructor(object, 1);
}

float Component(const D3DVECTOR& value, Axis axis) {
    switch (axis) {
    case Axis::X: return value.x;
    case Axis::Y: return value.y;
    case Axis::Z: return value.z;
    }
    return 0.0f;
}

void SetComponent(D3DVECTOR& value, Axis axis, float component) {
    switch (axis) {
    case Axis::X: value.x = component; break;
    case Axis::Y: value.y = component; break;
    case Axis::Z: value.z = component; break;
    }
}

bool IntervalsOverlapOpen(float firstMin, float firstMax,
                          float secondMin, float secondMax) {
    return firstMax > secondMin && secondMax > firstMin;
}

bool BoundsOverlap(const D3DVECTOR& firstMin, const D3DVECTOR& firstMax,
                   const D3DVECTOR& secondMin, const D3DVECTOR& secondMax,
                   bool includeY) {
    if (!IntervalsOverlapOpen(firstMin.z, firstMax.z,
                              secondMin.z, secondMax.z)) {
        return false;
    }
    if (!IntervalsOverlapOpen(firstMin.x, firstMax.x,
                              secondMin.x, secondMax.x)) {
        return false;
    }
    return !includeY || IntervalsOverlapOpen(firstMin.y, firstMax.y,
                                             secondMin.y, secondMax.y);
}

int CollisionCheckHorizontal(const XCollideBox& obstacle,
                              float& desiredPosition,
                              const XCollideBox& movingBox,
                              Axis axis, int ignoreY) {
    const D3DVECTOR& obstaclePosition = obstacle.Pos();
    const D3DVECTOR& movingPosition = movingBox.Pos();
    if (std::fabs(obstaclePosition.z - movingPosition.z) >
        obstacle.WidthZ() + movingBox.WidthZ()) {
        return 0;
    }

    const float halfExtent = axis == Axis::X
        ? movingBox.WidthHalfX() : movingBox.WidthHalfZ();
    const auto makeMovedBounds = [&]() {
        D3DVECTOR movedMin = movingBox.Node1();
        D3DVECTOR movedMax = movingBox.Node2();
        SetComponent(movedMin, axis, desiredPosition - halfExtent);
        SetComponent(movedMax, axis, desiredPosition + halfExtent);
        return std::pair<D3DVECTOR, D3DVECTOR>(movedMin, movedMax);
    };

    auto moved = makeMovedBounds();
    if (!BoundsOverlap(obstacle.Node1(), obstacle.Node2(),
                       moved.first, moved.second, ignoreY == 0)) {
        return 0;
    }

    const float obstacleMin = Component(obstacle.Node1(), axis);
    const float obstacleMax = Component(obstacle.Node2(), axis);
    const float movingMin = Component(moved.first, axis);
    if (movingMin > obstacleMin && obstacleMax > movingMin) {
        desiredPosition = obstacleMax + halfExtent;
    } else {
        desiredPosition = obstacleMin - halfExtent;
    }

    moved = makeMovedBounds();
    if (BoundsOverlap(obstacle.Node1(), obstacle.Node2(),
                      moved.first, moved.second, ignoreY == 0)) {
        desiredPosition = Component(movingPosition, axis);
    }
    return 1;
}
} // namespace

XCollideBox::XCollideBox(XApplication* appValue, float widthValue,
                         float heightValue)
    : app(appValue), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)), model(nullptr),
      widthX(widthValue), widthZ(widthValue),
      widthHalfX(widthValue * 0.5f), widthHalfZ(widthValue * 0.5f),
      height(heightValue), node1(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      node2(MakeD3DVector(0.0f, 0.0f, 0.0f)) {}

XCollideBox::XCollideBox(XApplication* appValue, const D3DVECTOR& size)
    : app(appValue), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)), model(nullptr),
      widthX(size.x), widthZ(size.z), widthHalfX(size.x * 0.5f),
      widthHalfZ(size.z * 0.5f), height(size.y),
      node1(MakeD3DVector(0.0f, 0.0f, 0.0f)), node2(MakeD3DVector(0.0f, 0.0f, 0.0f)) {}

XCollideBox::~XCollideBox() {}

const float& XCollideBox::WidthX() const { return widthX; }
const float& XCollideBox::WidthZ() const { return widthZ; }
const float& XCollideBox::WidthHalfX() const { return widthHalfX; }
const float& XCollideBox::WidthHalfZ() const { return widthHalfZ; }
const float& XCollideBox::Height() const { return height; }
const D3DVECTOR& XCollideBox::Pos() const { return pos; }
const D3DVECTOR& XCollideBox::Node1() const { return node1; }
const D3DVECTOR& XCollideBox::Node2() const { return node2; }

void XCollideBox::SetPos(const D3DVECTOR& newPosition) {
    SetPosX(newPosition.x);
    SetPosZ(newPosition.z);
    SetPosY(newPosition.y);
}

void XCollideBox::SetPosX(const float& x) {
    pos.x = x;
    node1.x = pos.x - widthHalfX;
    node2.x = pos.x + widthHalfX;
}

void XCollideBox::SetPosZ(const float& z) {
    pos.z = z;
    node1.z = pos.z - widthHalfZ;
    node2.z = pos.z + widthHalfZ;
}

void XCollideBox::SetPosY(const float& y) {
    pos.y = y;
    node1.y = pos.y;
    node2.y = pos.y + height;
}

int XCollideBox::CollisionCheck(const D3DVECTOR& point) const {
    return point.z > node1.z && node2.z > point.z &&
           point.x > node1.x && node2.x > point.x &&
           point.y > node1.y && node2.y > point.y;
}

int XCollideBox::CollisionCheck(const XCollideBox& box) const {
    return node2.z > box.Node1().z && box.Node2().z > node1.z &&
           node2.x > box.Node1().x && box.Node2().x > node1.x &&
           node2.y > box.Node1().y && box.Node2().y > node1.y;
}

int XCollideBox::CollisionCheckX(float& desiredX,
                                 const XCollideBox& otherBox,
                                 int ignoreY) const {
    return CollisionCheckHorizontal(*this, desiredX, otherBox, Axis::X,
                                    ignoreY);
}

int XCollideBox::CollisionCheckZ(float& desiredZ,
                                 const XCollideBox& otherBox,
                                 int ignoreY) const {
    return CollisionCheckHorizontal(*this, desiredZ, otherBox, Axis::Z,
                                    ignoreY);
}

int XCollideBox::CollisionCheckY(float& desiredY,
                                 const XCollideBox& otherBox) const {
    if (std::fabs(pos.z - otherBox.Pos().z) >
        widthZ + otherBox.WidthZ()) {
        return 0;
    }

    D3DVECTOR movedMin = otherBox.Node1();
    D3DVECTOR movedMax = otherBox.Node2();
    movedMin.y = desiredY;
    movedMax.y = desiredY + otherBox.Height();
    if (!BoundsOverlap(node1, node2, movedMin, movedMax, true)) {
        return 0;
    }

    // Choose the upper face only when the proposed feet are inside the box.
    if (movedMin.y > node1.y && movedMin.y < node2.y) {
        desiredY = node2.y;
    } else {
        desiredY = node1.y - otherBox.Height();
    }

    movedMin = otherBox.Node1();
    movedMax = otherBox.Node2();
    movedMin.y = desiredY;
    movedMax.y = desiredY + otherBox.Height();
    if (BoundsOverlap(node1, node2, movedMin, movedMax, true)) {
        desiredY = otherBox.Pos().y;
    }
    return 1;
}

void XCollideBox::Render() {}

XCollideSphere::XCollideSphere(XApplication* appValue, float radiusValue)
    : app(appValue), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)), radius(radiusValue),
      model(nullptr) {}

XCollideSphere::~XCollideSphere() {
    if (model != nullptr) {
        DestroyJObject3DX(model);
    }
    model = nullptr;
}

void XCollideSphere::SetPos(const D3DVECTOR& newPosition) {
    pos = newPosition;
}

void XCollideSphere::Render() {}
