#include "recovered_map_support.hpp"

#include <cstring>

unsigned short GetMapResId(int world, int level) {
    static const unsigned short mapIds[4][10] = {
        {0x011c, 0x0115, 0x0116, 0x0117, 0x0118,
         0x0119, 0x011a, 0x011b, 0x0114, 0x0109},
        {0x011d, 0x011e, 0x011f, 0x0120, 0x0121,
         0x0122, 0x0123, 0x0124, 0x0125, 0x0126},
        {0x012c, 0x012d, 0x012e, 0x012f, 0x0130,
         0x0131, 0x0132, 0x0133, 0x0134, 0x0135},
        {0x0253, 0x0255, 0x0256, 0x0257, 0x0258,
         0x0259, 0x025a, 0x025b, 0x025c, 0x023f}
    };
    if (world < 0 || world >= 4 || level < 0 || level >= 10)
        return 0;
    return mapIds[world][level];
}

unsigned short GetMapResId(XGameObject* game) {
    const XLevelStatus& status = game->app->GetLevelStatus();
    return GetMapResId(status.currentWorld, status.currentLevel);
}

unsigned short GetUndergroundTexture(XGameObject* game) {
    const int world = game->app->GetLevelStatus().currentWorld;
    if (world == 0 || world == 2)
        return 0x015b;
    if (world == 1)
        return 0x0291;
    return 0x0291;
}

XWater::XWater(XGameObject* _game)
    : game(_game), localCounter(0), initialised(0), waterU1(0.0f),
      waterV1(0.0f), waterU2(0.0f), waterV2(0.0f),
      water1(nullptr), water2(nullptr) {
    water1 = new JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (water1) {
        const int world = game->app->GetLevelStatus().currentWorld;
        water1->SetTexture(static_cast<WORD>(world == 2 ? 0x028f : 0x018e));
        water1->UsePerspective(1);
        water1->SetFilterState(JObject3D::FILTER_LINEAR);
        water1->SetAlphaState(JObject3D::ALPHA_TRANSPARENT);
        water1->SetAlphaFactor(0.4f);
    }

    water2 = new JObject3D_Rect(game->app, 1.0f, 1.0f);
    if (water2) {
        const int world = game->app->GetLevelStatus().currentWorld;
        water2->SetTexture(static_cast<WORD>(world == 2 ? 0x0290 : 0x01a6));
        water2->UsePerspective(1);
        water2->SetFilterState(JObject3D::FILTER_LINEAR);
        water2->SetAlphaState(JObject3D::ALPHA_PARTICLE);
        water2->SetAlphaFactor(0.6f);
    }
}

XWater::~XWater() {
    delete water1;
    water1 = nullptr;
    delete water2;
    water2 = nullptr;
}

void XWater::Init() {
    XMap* map = game->map;
    const int mapSizeX = map->GetMapSizeX();
    const int mapSizeZ = map->GetMapSizeZ();
    const float sizeX = static_cast<float>(mapSizeX) * 40.0f;
    const float sizeZ = static_cast<float>(mapSizeZ) * 40.0f;

    water1->SetUV(0.0f, static_cast<float>(mapSizeX), 0.0f,
                  static_cast<float>(mapSizeZ), 0.0f);
    D3DVECTOR scale1 = MakeD3DVector(sizeX, 0.0f, sizeZ);
    water1->SetScale(scale1);
    D3DVECTOR position1 = MakeD3DVector(sizeX * 0.5f, -38.0f, sizeZ * 0.5f);
    water1->SetWorldPos(position1);
    water1->UpdateWorldMatrix();

    water2->SetUV(0.0f, static_cast<float>(mapSizeX), 0.0f,
                  static_cast<float>(mapSizeZ), 0.0f);
    D3DVECTOR scale2 = MakeD3DVector(sizeX, 0.0f, sizeZ);
    water2->SetScale(scale2);
    D3DVECTOR position2 = MakeD3DVector(sizeX * 0.5f, -39.0f, sizeZ * 0.5f);
    water2->SetWorldPos(position2);
    water2->UpdateWorldMatrix();

    waterU1 = 0.0f;
    waterV1 = 0.0f;
    waterU2 = 0.0f;
    waterV2 = 0.0f;
    localCounter = 0;
    initialised = 1;
}

void XWater::Deinit() {
    initialised = 0;
}

void XWater::ProcessFrame() {
    if (!initialised)
        return;

    ++localCounter;
    waterU1 += 0.0006f;
    if (waterU1 >= 1.0f) waterU1 -= 1.0f;
    waterV1 += 0.0014f;
    if (waterV1 >= 1.0f) waterV1 -= 1.0f;
    waterU2 += 0.0003f;
    if (waterU2 >= 1.0f) waterU2 -= 1.0f;
    waterV2 += 0.0007f;
    if (waterV2 >= 1.0f) waterV2 -= 1.0f;

    XMap* map = game->map;
    const float u1End = static_cast<float>(map->GetMapSizeX()) + waterU1;
    const float v1End = static_cast<float>(map->GetMapSizeZ()) + waterV1;
    water1->SetUV(waterU1, u1End, waterV1, v1End, 0.0f);

    const float u2End = static_cast<float>(map->GetMapSizeX()) + waterU2;
    const float v2End = static_cast<float>(map->GetMapSizeZ()) + waterV2;
    water2->SetUV(waterU2, u2End, waterV2, v2End, 0.0f);
}

void XWater::Render() {
    if (!initialised)
        return;
    water2->Render();
    water1->Render();
}

XMapStats::XMapStats(int _world, int _level)
    : world(_world), level(_level), objectArray(nullptr), mapSizeX(0),
      mapSizeZ(0), numTorches(0), numEnemies(0), numKingEnemies(0),
      totalEnemyGold(0), totalKingEnemyGold(0), totalHiddenGold(0) {
    _LoadMapArray(GetMapResId(world, level));
    _ConstructStats();
}

XMapStats::~XMapStats() {
    delete[] objectArray;
    objectArray = nullptr;
}

void XMapStats::OutputLog() {
    char line[260];
    wsprintfA(line, "====================\n");
    OutputDebugStringA(line);
    wsprintfA(line, "Level = %01d-%02d\n", world + 1, level + 1);
    OutputDebugStringA(line);
    wsprintfA(line, "No of Torches = %d\n", numTorches);
    OutputDebugStringA(line);
    wsprintfA(line, "No of Enemies = %d\n", numEnemies);
    OutputDebugStringA(line);
    wsprintfA(line, "No of KingEnemies = %d\n", numKingEnemies);
    OutputDebugStringA(line);
    wsprintfA(line, "Total Enemy Gold = %d\n", totalEnemyGold);
    OutputDebugStringA(line);
    wsprintfA(line, "Total KingEnemy Gold = %d\n", totalKingEnemyGold);
    OutputDebugStringA(line);
    wsprintfA(line, "Total Hidden Gold = %d\n", totalHiddenGold);
    OutputDebugStringA(line);
    wsprintfA(line, "Total Gold = %d\n",
              totalEnemyGold + totalKingEnemyGold + totalHiddenGold);
    OutputDebugStringA(line);
    wsprintfA(line, "MapSize = %d\n", mapSizeZ);
    OutputDebugStringA(line);
}

void XMapStats::_LoadMapArray(int resId) {
    JStringList mapRows;
    JStringList sourceRows;
    GetStringListFromResource(sourceRows, resId);

    for (DWORD i = 0; i < sourceRows.Count(); ++i) {
        const JString& source = sourceRows.GetString(i);
        JString row(source);
        if (row.Length() != 0 && row.c_str()[0] != '_')
            mapRows.Append(row);
    }

    mapSizeX = 5;
    mapSizeZ = static_cast<int>(mapRows.Count());
    const int cellCount = mapSizeZ * mapSizeX;
    objectArray = new unsigned char[cellCount];
    std::memset(objectArray, 0, cellCount);

    for (int z = 0; z < mapSizeZ; ++z) {
        const DWORD rowIndex = static_cast<DWORD>(mapSizeZ - z - 1);
        JString row(mapRows.GetString(rowIndex));
        for (int sourceColumn = 8; sourceColumn <= 12; ++sourceColumn) {
            objectArray[z * mapSizeX + sourceColumn - 8] =
                static_cast<unsigned char>(row.c_str()[sourceColumn]);
        }
    }
}

void XMapStats::_ConstructStats() {
    for (int z = 0; z < mapSizeZ; ++z) {
        for (int x = 0; x < mapSizeX; ++x) {
            const unsigned char cell = objectArray[z * mapSizeX + x];
            if (cell == '+' || cell == '*') {
                ++numTorches;
                continue;
            }

            if (cell >= 'a' && cell <= 'h' && cell != 'e' && cell != 'g') {
                ++numEnemies;
                totalEnemyGold += 3;
                continue;
            }

            if (cell >= '0' && cell <= '4') {
                ++numKingEnemies;
                totalKingEnemyGold += 15;
                continue;
            }

            if (cell == 'j')
                totalHiddenGold += 15;
        }
    }
}
