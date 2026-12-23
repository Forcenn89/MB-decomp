#pragma once

#include "recovered_map_object.hpp"

class XEnemyBase;

class XCoin {
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1 };
    enum MOVESTATE : int { STAY = 0, BOUNCE = 1 };
    enum TYPE : int { SMALL = 0, MEDIUM = 1, HEART = 2 };

    XCoin(XGameObject* game, const D3DVECTOR& position, TYPE type);
    virtual ~XCoin();

    const LIVESTATE& GetState() const;
    void SetFloorLevel(int floorLevel);
    void SetRotationSpeed(float rotationSpeed);
    void SetMoveState(const MOVESTATE& moveState);
    int CollisionCheck_Hero(XHeroBase& hero);
    void Render();
    void ProcessFrame();

protected:
    void _ProcessFrame_Bounce();
    void _UpdateWorldMatrix();

private:
    XGameObject* game;
    TYPE type;
    LIVESTATE liveState;
    MOVESTATE moveState;
    unsigned int localCounter;
    D3DVECTOR pos;
    float yaw;
    int floorLevel;
    float verticalSpeed;
    float radius;
    float rotSpeed;
    unsigned int goldValue;
    JObject3DX* model;
    XShadowSimple* shadow;
};

class XCoinList {
public:
    explicit XCoinList(XGameObject* game);
    virtual ~XCoinList();

    XCoin* CreateCoin(const D3DVECTOR& position);
    XCoin* CreateHeart(const XEnemyBase& enemy);
    XCoin* CreateEnemyCoin(const XEnemyBase& enemy);
    void Empty();
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XCoin* coinArray[200];
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XCoin) == 68, "PDB XCoin");
static_assert(sizeof(XCoinList) == 808, "PDB XCoinList");
#endif
