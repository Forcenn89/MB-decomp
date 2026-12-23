#include "recovered_map.hpp"
#include "recovered_collidebox.hpp"

namespace {

constexpr float kMapCellSize = 40.0f;
constexpr float kMapLayerHeight = 25.0f;

bool AnyBlockedInRect(const XMap& map, const int* mapXs, int xCount,
                      const int* mapZs, int zCount, int mapY) {
    for (int z = 0; z < zCount; ++z) {
        for (int x = 0; x < xCount; ++x) {
            if (map.IsBlocked(mapXs[x], mapZs[z], mapY)) return true;
        }
    }
    return false;
}

bool AnyFloorMismatchOrInvisibleAlongX(const XMap& map, int mapX,
                                       const int* mapZs, int floorLevel) {
    for (int i = 0; i < 3; ++i) {
        if (map.IsFloorLevelDifferent(mapX, mapZs[i], floorLevel)) return true;
    }
    for (int i = 0; i < 3; ++i) {
        if (map.IsInvisibleBlock(mapX, mapZs[i])) return true;
    }
    return false;
}

bool AnyFloorMismatchOrInvisibleAlongZ(const XMap& map, int mapZ,
                                       const int* mapXs, int floorLevel) {
    for (int i = 0; i < 3; ++i) {
        if (map.IsFloorLevelDifferent(mapXs[i], mapZ, floorLevel)) return true;
    }
    for (int i = 0; i < 3; ++i) {
        if (map.IsInvisibleBlock(mapXs[i], mapZ)) return true;
    }
    return false;
}

} // namespace

int XMap::CollisionCheckX(float& desiredX,
                          const XCollideBox& collideBox) const {
    const float startX = collideBox.Pos().x;
    if (desiredX == startX) return 0;

    const int minX = ConvertPosXToMapX(
        desiredX - collideBox.WidthHalfX(), 1);
    const int maxX = ConvertPosXToMapX(
        desiredX + collideBox.WidthHalfX(), 0);
    const int mapZs[3] = {
        ConvertPosZToMapZ(collideBox.Node1().z, 1),
        ConvertPosZToMapZ(collideBox.Pos().z, 1),
        ConvertPosZToMapZ(collideBox.Node2().z, 0)
    };
    const int mapY = ConvertPosYToMapY(collideBox.Pos().y);
    int collided = 0;

    if (desiredX > startX) {
        if (AnyBlockedInRect(*this, &maxX, 1, mapZs, 3, mapY)) {
            desiredX = static_cast<float>(maxX) * kMapCellSize -
                       collideBox.WidthHalfX();
            collided = 1;
        }
    } else if (desiredX < startX) {
        if (AnyBlockedInRect(*this, &minX, 1, mapZs, 3, mapY)) {
            desiredX = static_cast<float>(minX + 1) * kMapCellSize +
                       collideBox.WidthHalfX();
            collided = 1;
        }
    }

    if (collided) {
        const int correctedXs[2] = {
            ConvertPosXToMapX(desiredX - collideBox.WidthHalfX(), 1),
            ConvertPosXToMapX(desiredX + collideBox.WidthHalfX(), 0)
        };
        if (AnyBlockedInRect(*this, correctedXs, 2, mapZs, 3, mapY)) {
            desiredX = startX;
        }
    }
    return collided;
}

int XMap::CollisionCheckZ(float& desiredZ,
                          const XCollideBox& collideBox) const {
    const float startZ = collideBox.Pos().z;
    if (desiredZ == startZ) return 0;

    const int minZ = ConvertPosZToMapZ(
        desiredZ - collideBox.WidthHalfZ(), 1);
    const int maxZ = ConvertPosZToMapZ(
        desiredZ + collideBox.WidthHalfZ(), 0);
    const int mapXs[3] = {
        ConvertPosXToMapX(collideBox.Node1().x, 1),
        ConvertPosXToMapX(collideBox.Pos().x, 1),
        ConvertPosXToMapX(collideBox.Node2().x, 0)
    };
    const int mapY = ConvertPosYToMapY(collideBox.Pos().y);
    int collided = 0;

    if (desiredZ > startZ) {
        if (AnyBlockedInRect(*this, mapXs, 3, &maxZ, 1, mapY)) {
            desiredZ = static_cast<float>(maxZ) * kMapCellSize -
                       collideBox.WidthHalfZ();
            collided = 1;
        }
    } else if (desiredZ < startZ) {
        if (AnyBlockedInRect(*this, mapXs, 3, &minZ, 1, mapY)) {
            desiredZ = static_cast<float>(minZ + 1) * kMapCellSize +
                       collideBox.WidthHalfZ();
            collided = 1;
        }
    }

    if (collided) {
        const int correctedZs[2] = {
            ConvertPosZToMapZ(desiredZ - collideBox.WidthHalfZ(), 1),
            ConvertPosZToMapZ(desiredZ + collideBox.WidthHalfZ(), 0)
        };
        if (AnyBlockedInRect(*this, mapXs, 3, correctedZs, 2, mapY)) {
            desiredZ = startZ;
        }
    }
    return collided;
}

int XMap::CollisionCheckY(float& desiredY,
                          const XCollideBox& collideBox) const {
    const D3DVECTOR& start = collideBox.Pos();
    const int mapXs[3] = {
        ConvertPosXToMapX(collideBox.Node1().x, 1),
        ConvertPosXToMapX(start.x, 1),
        ConvertPosXToMapX(collideBox.Node2().x, 0)
    };
    const int mapZs[3] = {
        ConvertPosZToMapZ(collideBox.Node1().z, 1),
        ConvertPosZToMapZ(start.z, 1),
        ConvertPosZToMapZ(collideBox.Node2().z, 0)
    };
    const int mapY = ConvertPosYToMapY(desiredY);
    int collided = 0;

    if (start.y > desiredY) {
        if (AnyBlockedInRect(*this, mapXs, 3, mapZs, 3, mapY)) {
            desiredY = static_cast<float>(mapY + 1) * kMapLayerHeight;
            collided = 1;
        }
    }

    if (collided) {
        const int correctedMapY = ConvertPosYToMapY(desiredY);
        if (AnyBlockedInRect(*this, mapXs, 3, mapZs, 3, correctedMapY)) {
            desiredY = start.y;
        }
    }
    return collided;
}

int XMap::CollisionCheckX_Floor(float& desiredX,
                                const XCollideBox& collideBox,
                                int floorLevel) const {
    const float startX = collideBox.Pos().x;
    const int leftX = ConvertPosXToMapX(
        desiredX - collideBox.WidthHalfX(), 1);
    const int rightX = ConvertPosXToMapX(
        desiredX + collideBox.WidthHalfX(), 0);
    const int mapZs[3] = {
        ConvertPosZToMapZ(collideBox.Node1().z, 1),
        ConvertPosZToMapZ(collideBox.Pos().z, 1),
        ConvertPosZToMapZ(collideBox.Node2().z, 0)
    };

    if (desiredX > startX &&
        AnyFloorMismatchOrInvisibleAlongX(*this, rightX, mapZs, floorLevel)) {
        desiredX = static_cast<float>(rightX) * kMapCellSize -
                   collideBox.WidthHalfX();
        return 1;
    }
    if (desiredX < startX &&
        AnyFloorMismatchOrInvisibleAlongX(*this, leftX, mapZs, floorLevel)) {
        desiredX = static_cast<float>(leftX + 1) * kMapCellSize +
                   collideBox.WidthHalfX();
        return 1;
    }
    return 0;
}

int XMap::CollisionCheckZ_Floor(float& desiredZ,
                                const XCollideBox& collideBox,
                                int floorLevel) const {
    const float startZ = collideBox.Pos().z;
    const int mapXs[3] = {
        ConvertPosXToMapX(collideBox.Node1().x, 1),
        ConvertPosXToMapX(collideBox.Pos().x, 1),
        ConvertPosXToMapX(collideBox.Node2().x, 0)
    };
    const int nearZ = ConvertPosZToMapZ(
        desiredZ - collideBox.WidthHalfZ(), 1);
    const int farZ = ConvertPosZToMapZ(
        desiredZ + collideBox.WidthHalfZ(), 0);

    if (desiredZ > startZ &&
        AnyFloorMismatchOrInvisibleAlongZ(*this, farZ, mapXs, floorLevel)) {
        desiredZ = static_cast<float>(farZ) * kMapCellSize -
                   collideBox.WidthHalfZ();
        return 1;
    }
    if (desiredZ < startZ &&
        AnyFloorMismatchOrInvisibleAlongZ(*this, nearZ, mapXs, floorLevel)) {
        desiredZ = static_cast<float>(nearZ + 1) * kMapCellSize +
                   collideBox.WidthHalfZ();
        return 1;
    }
    return 0;
}
