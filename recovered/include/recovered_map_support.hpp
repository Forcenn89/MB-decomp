#pragma once

#include "recovered_map.hpp"
#include "recovered_object3d.hpp"

unsigned short GetMapResId(XGameObject* game);
unsigned short GetMapResId(int world, int level);
unsigned short GetUndergroundTexture(XGameObject* game);

class XWater {
public:
    explicit XWater(XGameObject* game);
    virtual ~XWater();

    void Init();
    void Deinit();
    void ProcessFrame();
    void Render();

private:
    XGameObject* game;
    unsigned int localCounter;
    int initialised;
    float waterU1;
    float waterV1;
    float waterU2;
    float waterV2;
    JObject3D_Rect* water1;
    JObject3D_Rect* water2;
};

class XMapStats {
public:
    XMapStats(int world, int level);
    virtual ~XMapStats();
    void OutputLog();

protected:
    void _LoadMapArray(int resId);
    void _ConstructStats();

private:
    int world;
    int level;
    unsigned char* objectArray;
    int mapSizeX;
    int mapSizeZ;
    int numTorches;
    int numEnemies;
    int numKingEnemies;
    int totalEnemyGold;
    int totalKingEnemyGold;
    int totalHiddenGold;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XWater) == 40, "PDB XWater");
static_assert(sizeof(XMapStats) == 48, "PDB XMapStats");
#endif
