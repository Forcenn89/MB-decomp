#include "recovered_map.hpp"

#include "recovered_object3d.hpp"

#include <cmath>

namespace {

constexpr float kMapCellWidth = 40.0f;
constexpr float kMapCellHeight = 25.0f;

int PositionToCellLower(float position, float cellSize) {
    if (position < 0.0f)
        return -1;
    return static_cast<int>(position / cellSize);
}

int PositionToCellUpper(float position, float cellSize) {
    if (position < 0.0f)
        return -1;
    return static_cast<int>(std::ceil(position / cellSize)) - 1;
}

} // namespace

void XMap::Render() {
    mapChipObj->Render();
    undergroundObj->Render();
    if (goalObj)
        goalObj->Render();
}

int XMap::ConvertPosXToMapX(float posX, int lower) const {
    return lower ? PositionToCellLower(posX, kMapCellWidth)
                 : PositionToCellUpper(posX, kMapCellWidth);
}

int XMap::ConvertPosZToMapZ(float posZ, int lower) const {
    return lower ? PositionToCellLower(posZ, kMapCellWidth)
                 : PositionToCellUpper(posZ, kMapCellWidth);
}

int XMap::ConvertPosYToMapY(float posY) const {
    return PositionToCellLower(posY, kMapCellHeight);
}

int XMap::GetFloorLevel(int x, int z) const {
    if (_IsOutsideMap(x, z))
        return -1;

    const int index = z * mapSizeX + x;
    const BYTE level = floorArray[index];
    if (level < static_cast<BYTE>('0') || level > static_cast<BYTE>('9'))
        return -1;
    return static_cast<int>(level) - static_cast<int>('0');
}

const D3DVECTOR& XMap::GetGoalPos() const {
    return goalPos;
}

int XMap::CollisionCheckY(float& desiredY,
                          const float& posX,
                          const float& posZ) const {
    const int mapX = ConvertPosXToMapX(posX, 1);
    const int mapZ = ConvertPosZToMapZ(posZ, 1);
    const int mapY = ConvertPosYToMapY(desiredY);
    if (!IsBlocked(mapX, mapZ, mapY))
        return 0;

    desiredY = static_cast<float>(mapY + 1) * kMapCellHeight;
    return 1;
}

int XMap::IsBlocked(int mapX, int mapZ, int mapY) const {
    if (_IsOutsideMap(mapX, mapZ))
        return 1;
    return mapY < GetFloorLevel(mapX, mapZ) ? 1 : 0;
}

int XMap::IsBlockedFloat(float posX, float posZ, float posY) const {
    const int mapX = ConvertPosXToMapX(posX, 1);
    const int mapZ = ConvertPosZToMapZ(posZ, 1);
    const int mapY = ConvertPosYToMapY(posY);
    return IsBlocked(mapX, mapZ, mapY);
}

int XMap::IsFloorLevelDifferent(int mapX, int mapZ, int floorHeight) const {
    if (_IsOutsideMap(mapX, mapZ))
        return 1;
    return GetFloorLevel(mapX, mapZ) != floorHeight ? 1 : 0;
}

int XMap::IsInvisibleBlock(int mapX, int mapZ) const {
    const int index = mapZ * mapSizeX + mapX;
    return objectArray[index] == static_cast<BYTE>('!') ? 1 : 0;
}

int XMap::UseWater() const {
    return useWater;
}

int XMap::ReadyForWarp() const {
    return readyForWarp;
}

void XMap::CloseWarpZone() {
    localCounter = 0;
    readyForWarp = 0;
}

int XMap::_IsOutsideMap(int mapX, int mapZ) const {
    return mapX < 0 || mapX >= mapSizeX || mapZ < 0 || mapZ >= mapSizeZ;
}
