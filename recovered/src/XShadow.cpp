#include "recovered_application.hpp"
#include "recovered_collidebox.hpp"
#include "recovered_map.hpp"
#include "recovered_map_object.hpp"
#include "recovered_object3d.hpp"
#include "recovered_platform.hpp"
#include "recovered_standard.hpp"

#include <algorithm>

namespace {
constexpr float kMapCellSize = 40.0f;       // 0x004b60a4
constexpr float kFloorHeight = 25.0f;       // 0x004b6220
constexpr float kFloorOffset = 0.2f;        // 0x004b604c
constexpr float kShadowTopOffset = 0.4f;    // 0x004b641c
constexpr float kHalf = 0.5f;               // 0x004b5370
constexpr float kHeroShadowHalf = 17.5f;    // 0x004b6a98
constexpr float kPlatformHalf = 20.0f;      // 0x004b5f18
constexpr float kPlatformShadowSize = 35.0f;// 0x004b6480

float FloorY(int floorLevel) {
    return static_cast<float>(floorLevel) * kFloorHeight + kFloorOffset;
}

void DrawShadowPatch(JObject3D_Shadow* shadow, float size,
                     float left, float right, float nearZ, float farZ,
                     float floorY, float u0, float u1, float v0, float v1) {
    D3DVECTOR center = MakeD3DVector((left + right) * kHalf, floorY,
                     (nearZ + farZ) * kHalf);
    shadow->SetWorldPos(center);
    shadow->SetUV(u0, u1, v0, v1, 0.0f);
    shadow->SetScale(MakeD3DVector((right - left) / size, 0.0f,
                               (farZ - nearZ) / size));
    shadow->UpdateWorldMatrix();
    shadow->Render();
}
}

XShadow::XShadow(XGameObject* _game, float _size)
    : game(_game), size(_size), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      shadow{nullptr, nullptr, nullptr, nullptr} {
    for (JObject3D_Shadow*& item : shadow) {
        item = new JObject3D_Shadow(game->app, size, size);
        item->SetTexture(0xa3);
    }
}

XShadow::~XShadow() {
    for (JObject3D_Shadow*& item : shadow) {
        delete item;
        item = nullptr;
    }
}

void XShadow::SetPos(const D3DVECTOR& _pos) {
    pos = _pos;
}

void XShadow::Render() {
    const float halfSize = size * kHalf;
    const float left = pos.x - halfSize;
    const float right = pos.x + halfSize;
    const float nearZ = pos.z - halfSize;
    const float farZ = pos.z + halfSize;

    XMap* map = game->map;
    const int x0 = map->ConvertPosXToMapX(left, 1);
    const int x1 = map->ConvertPosXToMapX(right, 0);
    const int z0 = map->ConvertPosZToMapZ(nearZ, 1);
    const int z1 = map->ConvertPosZToMapZ(farZ, 0);

    const int floor[4] = {
        map->GetFloorLevel(x0, z0), map->GetFloorLevel(x1, z0),
        map->GetFloorLevel(x0, z1), map->GetFloorLevel(x1, z1)
    };

    float splitX = left;
    float splitZ = nearZ;
    if (floor[0] != floor[1] || floor[2] != floor[3])
        splitX = static_cast<float>(x0 + 1) * kMapCellSize;
    if (floor[0] != floor[2] || floor[1] != floor[3])
        splitZ = static_cast<float>(z0 + 1) * kMapCellSize;

    const float splitU = (splitX - left) / size;
    const float splitV = (splitZ - nearZ) / size;
    const float visibleTop = pos.y + kShadowTopOffset;

    const float floorY0 = FloorY(floor[0]);
    if (floorY0 > 0.0f && visibleTop > floorY0)
        DrawShadowPatch(shadow[0], size, left, splitX, nearZ, splitZ,
                        floorY0, 0.0f, splitU, splitV, 1.0f);

    const float floorY1 = FloorY(floor[1]);
    if (floorY1 > 0.0f && visibleTop > floorY1)
        DrawShadowPatch(shadow[1], size, splitX, right, nearZ, splitZ,
                        floorY1, splitU, 1.0f, splitV, 1.0f);

    const float floorY2 = FloorY(floor[2]);
    if (floorY2 > 0.0f && visibleTop > floorY2)
        DrawShadowPatch(shadow[2], size, left, splitX, splitZ, farZ,
                        floorY2, 0.0f, splitU, 0.0f, splitV);

    const float floorY3 = FloorY(floor[3]);
    if (floorY3 > 0.0f && visibleTop > floorY3)
        DrawShadowPatch(shadow[3], size, splitX, right, splitZ, farZ,
                        floorY3, splitU, 1.0f, 0.0f, splitV);
}

XShadowSimple::XShadowSimple(XGameObject* _game, float scale)
    : game(_game), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)), shadow(nullptr) {
    shadow = new JObject3D_Shadow(game->app, scale, scale);
    shadow->SetTexture(0xa3);
}

XShadowSimple::~XShadowSimple() {
    delete shadow;
    shadow = nullptr;
}

void XShadowSimple::SetPos(const D3DVECTOR& _pos) {
    pos.x = _pos.x;
    pos.z = _pos.z;
    pos.y = _pos.y + kFloorOffset;
}

void XShadowSimple::SetPosXZ(const D3DVECTOR& _pos) {
    pos.x = _pos.x;
    pos.z = _pos.z;
}

void XShadowSimple::SetScale(float scale) {
    shadow->SetScale(MakeD3DVector(scale, 0.0f, scale));
}

void XShadowSimple::SetFloorLevel(int floorLevel) {
    pos.y = FloorY(floorLevel);
}

void XShadowSimple::Render() {
    shadow->SetWorldPos(pos);
    shadow->UpdateWorldMatrix();
    shadow->Render();
}

XShadowOnPlatform::XShadowOnPlatform(XGameObject* _game)
    : game(_game), pPlatformBox(nullptr), shadow{nullptr, nullptr} {
    for (JObject3D_Shadow*& item : shadow) {
        item = new JObject3D_Shadow(game->app,
                                    kPlatformShadowSize,
                                    kPlatformShadowSize);
        item->SetTexture(0xa3);
    }
}

XShadowOnPlatform::~XShadowOnPlatform() {
    for (JObject3D_Shadow*& item : shadow) {
        delete item;
        item = nullptr;
    }
}

void XShadowOnPlatform::SetPlatformBoxPtr(XCollideBox* _pPlatformBox) {
    pPlatformBox = _pPlatformBox;
}

void XShadowOnPlatform::Render() {
    RenderShadow(game->heroA, shadow[0]);
    RenderShadow(game->heroB, shadow[1]);
}

void XShadowOnPlatform::RenderShadow(XHeroBase* hero,
                                     JObject3D_Shadow* shadowObject) {
    const XHeroBase::LIVESTATE liveState = hero->GetLiveState();
    if (liveState != XHeroBase::NORMAL && liveState != XHeroBase::DYING)
        return;

    const D3DVECTOR& heroPos = hero->GetPos();
    const D3DVECTOR& platformTop = pPlatformBox->Node2();
    if (platformTop.y > heroPos.y)
        return;

    const float heroLeft = heroPos.x - kHeroShadowHalf;
    const float heroRight = heroPos.x + kHeroShadowHalf;
    const float heroNear = heroPos.z - kHeroShadowHalf;
    const float heroFar = heroPos.z + kHeroShadowHalf;
    const D3DVECTOR& platformPos = pPlatformBox->Pos();
    const float platformLeft = platformPos.x - kPlatformHalf;
    const float platformRight = platformPos.x + kPlatformHalf;
    const float platformNear = platformPos.z - kPlatformHalf;
    const float platformFar = platformPos.z + kPlatformHalf;

    if (platformLeft >= heroRight || heroLeft >= platformRight ||
        platformNear >= heroFar || heroNear >= platformFar)
        return;

    const float left = GetMaxF(heroLeft, platformLeft);
    const float right = GetMinF(heroRight, platformRight);
    const float nearZ = GetMaxF(heroNear, platformNear);
    const float farZ = GetMinF(heroFar, platformFar);
    const float u0 = std::max(0.0f, (platformLeft - heroLeft) /
                                       kPlatformShadowSize);
    const float u1 = std::min(1.0f, (platformRight - heroLeft) /
                                       kPlatformShadowSize);
    const float z0 = std::max(0.0f, (platformNear - heroNear) /
                                       kPlatformShadowSize);
    const float z1 = std::min(1.0f, (platformFar - heroNear) /
                                       kPlatformShadowSize);

    D3DVECTOR center = MakeD3DVector((left + right) * kHalf,
                     platformTop.y + kFloorOffset,
                     (nearZ + farZ) * kHalf);
    shadowObject->SetWorldPos(center);
    shadowObject->SetUV(u0, u1, 1.0f - z1, 1.0f - z0, 0.0f);
    shadowObject->SetScale(MakeD3DVector((right - left) / kPlatformShadowSize,
                                     0.0f,
                                     (farZ - nearZ) / kPlatformShadowSize));
    shadowObject->UpdateWorldMatrix();
    shadowObject->Render();
}
