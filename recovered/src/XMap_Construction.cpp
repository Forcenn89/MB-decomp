#include "recovered_map.hpp"
#include "recovered_map_support.hpp"

#include "recovered_coin.hpp"
#include "recovered_enemy.hpp"
#include "recovered_map_object.hpp"
#include "recovered_object3d.hpp"
#include "recovered_particle.hpp"
#include "recovered_platform.hpp"

#include <cmath>
#include <initializer_list>
#include <utility>

namespace {

constexpr float kMapCell = 40.0f;
constexpr float kMapCenter = 20.0f;
constexpr float kFloorStep = 25.0f;
constexpr float kUvInset = 1.0f / 256.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = 1.57079632679489661923f;

struct Rotation {
    JAXIS axis;
    float angle;
};

JObject3D_Rect* AddRect(JObject3DList& list, CD3DApplication* app,
                        float sizeX, float sizeZ, WORD texture,
                        float u0, float u1, float v0, float v1,
                        const D3DVECTOR& offset,
                        std::initializer_list<Rotation> rotations) {
    JObject3D_Rect* rect = new JObject3D_Rect(app, sizeX, sizeZ);
    if (rect == nullptr)
        return nullptr;

    rect->SetTexture(texture);
    rect->SetUV(u0, u1, v0, v1, kUvInset);
    for (const Rotation& rotation : rotations)
        rect->Rotate(rotation.axis, rotation.angle);
    // The original transforms each temporary rectangle's vertices before
    // merging the pieces into the final map mesh.
    rect->Shift(offset);
    list.Append(rect);
    return rect;
}

void MergeParts(const JObject3DList& parts, JObject3D& mesh) {
    DWORD vertexBase = 0;
    DWORD indexBase = 0;
    for (DWORD partIndex = 0; partIndex < parts.Count(); ++partIndex) {
        JObject3D* part = static_cast<JObject3D*>(parts.GetAt(partIndex));
        const DWORD partVertexCount = part->GetVertexCount();
        const DWORD partIndexCount = part->GetIndexCount();

        for (DWORD index = 0; index < partIndexCount; ++index) {
            const WORD adjusted = static_cast<WORD>(
                part->GetIndexAt(index) + vertexBase);
            mesh.SetIndexAt(indexBase + index, adjusted);
        }
        for (DWORD index = 0; index < partVertexCount; ++index)
            mesh.SetVertexAt(vertexBase + index, part->GetVertexAt(index));

        vertexBase += partVertexCount;
        indexBase += partIndexCount;
    }
}

void GetPartCounts(const JObject3DList& parts, DWORD& vertices,
                   DWORD& indices) {
    vertices = 0;
    indices = 0;
    for (DWORD index = 0; index < parts.Count(); ++index) {
        const JObject3D* part =
            static_cast<const JObject3D*>(parts.GetAt(index));
        vertices += part->GetVertexCount();
        indices += part->GetIndexCount();
    }
}

bool IsFenceCell(BYTE value) {
    return value == '/' || value == 'v' || value == 'w';
}

} // namespace

XMap::XMap(XGameObject* _game, int resId)
    : game(_game), localCounter(0), useWater(0), wallArray(nullptr),
      floorArray(nullptr), objectArray(nullptr), mapChipObj(nullptr),
      undergroundObj(nullptr), goalObj(nullptr), mapSizeX(0), mapSizeZ(0),
      mapTextureId(0), goalPos{0.0f, 0.0f, 0.0f}, readyForWarp(0) {
    const int world = game->app->GetLevelStatus().currentWorld;
    if (world == 0)
        mapTextureId = 0x009c;
    else if (world == 1)
        mapTextureId = 0x00fb;
    else if (world == 2)
        mapTextureId = 0x00fc;
    else
        mapTextureId = 0x02b5;

    _LoadMapArray(resId);
    _ConstructFloorAndWall();
    _ConstructWallObjects();
    _ConstructObjects();
}

XMap::~XMap() {
    delete[] wallArray;
    wallArray = nullptr;
    delete[] floorArray;
    floorArray = nullptr;
    delete[] objectArray;
    objectArray = nullptr;
    delete mapChipObj;
    mapChipObj = nullptr;
    delete undergroundObj;
    undergroundObj = nullptr;
    delete goalObj;
    goalObj = nullptr;
}

void XMap::ProcessFrame() {
    ++localCounter;

    if (!readyForWarp && localCounter > 300) {
        bool canWarp = false;
        if (game->boss == nullptr) {
            canWarp = game->torchList->GetLitTorch() >=
                      game->torchList->GetNumTorch();
        } else if (game->boss->BossDefeated()) {
            canWarp = true;
        }
        if (canWarp) {
            readyForWarp = 1;
            return;
        }
    }

    if (!readyForWarp)
        return;

    if (localCounter % 60 == 0) {
        D3DVECTOR ringPos = goalPos;
        ringPos.y += 0.5f;
        game->particleList->CreateWarpRing(ringPos);
    }

    if (localCounter % 120 == 0) {
        const D3DVECTOR& cameraPos = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x00ea, goalPos.z, cameraPos.z);
    }
}

void XMap::_ConstructFloorAndWall() {
    JObject3DList mapChipList;
    JObject3DList undergroundList;
    _CreateSideWalls(mapChipList, undergroundList);

    for (int z = 0; z < mapSizeZ; ++z) {
        const float posZ = static_cast<float>(z) * kMapCell + kMapCenter;
        _CreateBackWalls(mapChipList, wallArray[z], posZ);
    }

    for (int z = 0; z < mapSizeZ; ++z) {
        const float posZ = static_cast<float>(z) * kMapCell + kMapCenter;
        for (int x = 0; x < mapSizeX; ++x) {
            const float posX = static_cast<float>(x) * kMapCell + kMapCenter;
            _CreateUnderground(undergroundList, x, z, posX, posZ);

            const BYTE value = floorArray[z * mapSizeX + x];
            if (value < '0' || value > '9')
                continue;

            const int floorHeight = GetFloorLevel(x, z);
            for (int wallHeight = 0; wallHeight < floorHeight; ++wallHeight)
                _CreateWalls(mapChipList, wallHeight, x, z, posX, posZ);
            _CreateFloor(mapChipList, floorHeight, posX, posZ);
        }
    }

    for (int z = 0; z < mapSizeZ; ++z) {
        const float posZ = static_cast<float>(z) * kMapCell + kMapCenter;
        for (int x = 0; x < mapSizeX; ++x) {
            const int index = z * mapSizeX + x;
            if (floorArray[index] != 'H')
                continue;

            const float posX = static_cast<float>(x) * kMapCell + kMapCenter;
            const int height = GetFloorLevel(x, z - 1);
            _CreateBridge(mapChipList, height, posX, posZ);
            floorArray[index] = static_cast<BYTE>(height + '0');
        }
    }

    DWORD vertexCount = 0;
    DWORD indexCount = 0;
    GetPartCounts(mapChipList, vertexCount, indexCount);
    mapChipObj = new JObject3D(game->app, vertexCount, indexCount);
    MergeParts(mapChipList, *mapChipObj);
    mapChipObj->SetTexture(mapTextureId);
    mapChipObj->UsePerspective(1);

    GetPartCounts(undergroundList, vertexCount, indexCount);
    undergroundObj = new JObject3D(game->app, vertexCount, indexCount);
    MergeParts(undergroundList, *undergroundObj);
    undergroundObj->SetTexture(GetUndergroundTexture(game));
    undergroundObj->UsePerspective(1);
}

void XMap::_ConstructWallObjects() {
    for (int z = 0; z < mapSizeZ; ++z) {
        const float posZ = static_cast<float>(z) * kMapCell + kMapCenter;
        const BYTE wall = wallArray[z];
        if (wall == '-')
            continue;
        if (wall == 'W') {
            useWater = 1;
            continue;
        }
        if (wall == 'C') {
            const D3DVECTOR candlePos = MakeD3DVector(0.0f, 0.0f, posZ);
            game->candleList->CreateCandle(candlePos);
        }
    }
}

void XMap::_ConstructObjects() {
    for (int z = 0; z < mapSizeZ; ++z) {
        const float posZ = static_cast<float>(z) * kMapCell + kMapCenter;
        for (int x = 0; x < mapSizeX; ++x) {
            const float posX = static_cast<float>(x) * kMapCell + kMapCenter;
            const int index = z * mapSizeX + x;
            const BYTE type = objectArray[index];
            const int floorLevel = GetFloorLevel(x, z);
            const D3DVECTOR pos = MakeD3DVector(
                posX, static_cast<float>(floorLevel) * kFloorStep, posZ
            );

            if (type == '-' || type == '!')
                continue;
            if (type == '#') {
                _CreateGoal(floorLevel, posX, posZ);
                continue;
            }
            if (type == '$') {
                XCoin* coin = game->coinList->CreateCoin(pos);
                coin->SetFloorLevel(floorLevel);
                continue;
            }
            if (type == '*') {
                XTorch* torch = game->torchList->CreateTorch(pos, 1);
                torch->SetFloorLevel(floorLevel);
                continue;
            }
            if (type == '+') {
                XTorch* torch = game->torchList->CreateTorch(pos, 0);
                torch->SetFloorLevel(floorLevel);
                continue;
            }

            if (type == '/') {
                const BYTE left = x > 0
                    ? objectArray[z * mapSizeX + x - 1] : 0xff;
                const BYTE right = x + 1 < mapSizeX
                    ? objectArray[z * mapSizeX + x + 1] : 0xff;
                const BYTE front = z > 0
                    ? objectArray[(z - 1) * mapSizeX + x] : 0xff;
                const BYTE back = z + 1 < mapSizeZ
                    ? objectArray[(z + 1) * mapSizeX + x] : 0xff;
                const bool l = IsFenceCell(left);
                const bool r = IsFenceCell(right);
                const bool b = IsFenceCell(back);
                const bool f = IsFenceCell(front);
                BYTE fenceType = 0;

                if (l && !r && !b && f) fenceType = '1';
                else if (l && !r && b && !f) fenceType = '2';
                else if (!l && r && !b && f) fenceType = '3';
                else if (!l && r && b && !f) fenceType = '4';
                else if (l && r && !b && f) fenceType = '5';
                else if (l && !r && b && f) fenceType = '6';
                else if (!l && r && b && f) fenceType = '7';
                else if (l && r && b && !f) fenceType = '8';
                else if ((l || r) && !b && !f) fenceType = 'X';
                else if (!l && !r && (b || f)) fenceType = 'Z';

                if (fenceType != 0) {
                    XStaticObjBase* fence =
                        game->staticObjList->CreateFence(pos, fenceType);
                    if (fence != nullptr)
                        fence->SetFloorLevel(floorLevel);
                }
                continue;
            }

            if (type >= 'A' && type <= 'G') {
                XPlatformBase* platform =
                    game->platformList->CreatePlatform(pos, type);
                platform->SetFloorLevel(floorLevel);
                continue;
            }
            if (type >= 'H' && type <= 'Z') {
                XStaticObjBase* object =
                    game->staticObjList->CreateObject(pos, type);
                object->SetFloorLevel(floorLevel);
                continue;
            }
            if ((type >= 'a' && type <= 'z') ||
                (type >= '0' && type <= '5')) {
                XEnemyBase* enemy = game->enemyList->CreateEnemy(pos, type);
                enemy->SetFloorLevel(floorLevel);
                continue;
            }

            switch (type) {
            case '6':
                game->boss = new XBoss_Dragon(game, pos);
                break;
            case '7':
                game->boss = new XBoss_Genie(game, pos);
                break;
            case '8':
                game->boss = new XBoss_Nest(game, pos);
                break;
            case '9':
                game->boss = new XBoss_Wizard(game, pos);
                break;
            default:
                break;
            }
        }
    }
}

void XMap::_CreateFloor(JObject3DList& mapChipList, int heightLevel,
                        float posX, float posZ) {
    const D3DVECTOR pos = MakeD3DVector(
        posX, static_cast<float>(heightLevel) * kFloorStep, posZ
    );
    AddRect(mapChipList, game->app, kMapCell, kMapCell, mapTextureId,
            0.0f, 0.25f, 0.0f, 0.25f, pos, {});
}

void XMap::_CreateBridge(JObject3DList& mapChipList, int heightLevel,
                         float posX, float posZ) {
    const D3DVECTOR topPos = MakeD3DVector(
        posX, static_cast<float>(heightLevel) * kFloorStep, posZ
    );
    AddRect(mapChipList, game->app, kMapCell, kMapCell, mapTextureId,
            0.0f, 0.25f, 0.75f, 1.0f, topPos, {});

    const D3DVECTOR sidePos = MakeD3DVector(
        posX + kMapCenter,
        static_cast<float>(heightLevel) * kFloorStep - 5.0f,
        posZ
    );
    AddRect(mapChipList, game->app, kMapCell, 10.0f, mapTextureId,
            0.25f, 0.5f, 0.75f, 0.8125f, sidePos,
            {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
}

void XMap::_CreateWalls(JObject3DList& mapChipList, int wallHeightLevel,
                        int x, int z, float posX, float posZ) {
    const float wallY =
        static_cast<float>(wallHeightLevel) * kFloorStep + 12.5f;

    if (GetFloorLevel(x + 1, z) <= wallHeightLevel) {
        const D3DVECTOR pos = MakeD3DVector(posX + kMapCenter, wallY, posZ);
        AddRect(mapChipList, game->app, kMapCell, kFloorStep, mapTextureId,
                0.0f, 0.25f, 0.25f, 0.40625f, pos,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
    }
    if (GetFloorLevel(x, z + 1) <= wallHeightLevel) {
        const D3DVECTOR pos = MakeD3DVector(posX, wallY, posZ + kMapCenter);
        AddRect(mapChipList, game->app, kMapCell, kFloorStep, mapTextureId,
                0.25f, 0.5f, 0.25f, 0.40625f, pos,
                {{JAXIS_Y, kPi}, {JAXIS_X, kHalfPi}});
    }
    if (GetFloorLevel(x, z - 1) <= wallHeightLevel) {
        const D3DVECTOR pos = MakeD3DVector(posX, wallY, posZ - kMapCenter);
        AddRect(mapChipList, game->app, kMapCell, kFloorStep, mapTextureId,
                0.25f, 0.5f, 0.25f, 0.40625f, pos,
                {{JAXIS_X, -kHalfPi}});
    }
}

void XMap::_CreateBackWalls(JObject3DList& mapChipList, unsigned char type,
                            float posZ) {
    (void)type;
    const D3DVECTOR pos = MakeD3DVector(0.0f, 120.0f, posZ);
    AddRect(mapChipList, game->app, kMapCell, 240.0f, mapTextureId,
            0.5f, 0.75f, 0.0f, 1.0f, pos,
            {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
}

void XMap::_CreateSideWalls(JObject3DList& mapChipList,
                            JObject3DList& undergroundList) {
    for (int x = 0; x < mapSizeX; ++x) {
        const float posX = static_cast<float>(x) * kMapCell + kMapCenter;
        const D3DVECTOR first = MakeD3DVector(posX, 160.0f, 0.0f);
        AddRect(mapChipList, game->app, kMapCell, 320.0f, mapTextureId,
                0.75f, 1.0f, 0.0f, 1.0f, first,
                {{JAXIS_Y, kPi}, {JAXIS_X, kHalfPi}});

        const D3DVECTOR second = MakeD3DVector(
            posX, 160.0f, static_cast<float>(mapSizeZ) * kMapCell
        );
        AddRect(mapChipList, game->app, kMapCell, 320.0f, mapTextureId,
                0.75f, 1.0f, 0.0f, 1.0f, second,
                {{JAXIS_X, -kHalfPi}});
    }

    for (int side = 0; side < 2; ++side) {
        const float rowCenter = static_cast<float>(side) * kMapCell +
                                kMapCenter;
        const float mapEdgeX = static_cast<float>(mapSizeX) * kMapCell;
        const D3DVECTOR mapFront = MakeD3DVector(mapEdgeX, 160.0f, -rowCenter);
        AddRect(mapChipList, game->app, kMapCell, 320.0f, mapTextureId,
                0.5f, 0.75f, 0.0f, 1.0f, mapFront,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});

        const D3DVECTOR mapBack = MakeD3DVector(
            mapEdgeX, 160.0f,
            static_cast<float>(mapSizeZ) * kMapCell + rowCenter
        );
        AddRect(mapChipList, game->app, kMapCell, 320.0f, mapTextureId,
                0.5f, 0.75f, 0.0f, 1.0f, mapBack,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});

        const float outsideZ = -rowCenter;
        const D3DVECTOR first = MakeD3DVector(mapEdgeX, -100.0f, outsideZ);
        AddRect(undergroundList, game->app, kMapCell, 200.0f,
                GetUndergroundTexture(game), 0.0f, 0.25f, 0.0f, 1.0f, first,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});

        const D3DVECTOR second = MakeD3DVector(
            mapEdgeX,
            -100.0f,
            static_cast<float>(mapSizeZ) * kMapCell + rowCenter
        );
        AddRect(undergroundList, game->app, kMapCell, 200.0f,
                GetUndergroundTexture(game), 0.0f, 0.25f, 0.0f, 1.0f, second,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
    }
}

void XMap::_CreateUnderground(JObject3DList& undergroundList, int x, int z,
                              float posX, float posZ) {
    const WORD texture = GetUndergroundTexture(game);
    const int current = GetFloorLevel(x, z);

    if (current < 0) {
        if (x != 0) return;
        const D3DVECTOR pos = MakeD3DVector(posX - kMapCenter, -100.0f, posZ);
        AddRect(undergroundList, game->app, kMapCell, 200.0f, texture,
                0.125f, 0.375f, 0.0f, 1.0f, pos,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
        return;
    }

    if (GetFloorLevel(x + 1, z) < 0) {
        const D3DVECTOR pos = MakeD3DVector(posX + kMapCenter, -100.0f, posZ);
        AddRect(undergroundList, game->app, kMapCell, 200.0f, texture,
                0.125f, 0.375f, 0.0f, 1.0f, pos,
                {{JAXIS_Y, -kHalfPi}, {JAXIS_Z, -kHalfPi}});
    }
    if (GetFloorLevel(x, z + 1) < 0) {
        const D3DVECTOR pos = MakeD3DVector(posX, -100.0f, posZ + kMapCenter);
        AddRect(undergroundList, game->app, kMapCell, 200.0f, texture,
                0.625f, 0.875f, 0.0f, 1.0f, pos,
                {{JAXIS_Y, kPi}, {JAXIS_X, kHalfPi}});
    }
    if (GetFloorLevel(x, z - 1) < 0) {
        const D3DVECTOR pos = MakeD3DVector(posX, -100.0f, posZ - kMapCenter);
        AddRect(undergroundList, game->app, kMapCell, 200.0f, texture,
                0.625f, 0.875f, 0.0f, 1.0f, pos,
                {{JAXIS_X, -kHalfPi}});
    }
}

void XMap::_CreateGoal(int heightLevel, float posX, float posZ) {
    goalPos.x = posX;
    goalPos.y = static_cast<float>(heightLevel) * kFloorStep + 0.1f;
    goalPos.z = posZ;

    goalObj = new JObject3D_Rect(game->app, 88.0f, 88.0f);
    goalObj->SetTexture(0x01a4);
    goalObj->UsePerspective(1);
    goalObj->SetFilterState(JObject3D::FILTER_LINEAR);
    goalObj->Shift(goalPos);
}
