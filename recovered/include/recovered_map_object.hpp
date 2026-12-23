#pragma once

#include "recovered_application.hpp"
#include "recovered_particle.hpp"

class JObject3DX;
class JObject3D_Shadow;
class XCollideBox;
class XStaticObj_CollideBox;
class XStaticObj_PotLarge;
class XStaticObj_Pot;
class XStaticObj_Barrel;
class XStaticObj_Pillar;
class XStaticObj_PillarSmall;
class XStaticObj_Tree;
class XStaticObj_Plant;
class XStaticObj_Cannon;
class XStaticObj_CannonR;
class XStaticObj_RocketLauncher;
class XStaticObj_Shop;
class XStaticObj_Fence;
class XStaticObj_GenieLamp;
class XEnemyBase;
class XShadow;

struct XHeroInput {
    int keyRight, keyLeft, keyUp, keyDown;
    int keyControlUsed;
    int button1Pressed, button1Down;
    int button2Pressed, button2Down;
    float valueX, valueY;
};

// Hero storage contract reconstructed from MageBros.pdb; method bodies live in
// the recovered XHero translation unit.
class XHeroBase {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct RecoveryTestAccess;
#endif
    friend class XEnemy_FloorFan;
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1, WARP = 2, DYING = 3,
                           DEAD = 4, COMPLETED = 5 };
    enum JUMPSTATE : int { LAND = 0, JUMP = 1, FALL = 2 };

    explicit XHeroBase(XGameObject* game);
    virtual ~XHeroBase();
    virtual int IsHeroA() const = 0;
    virtual void _UpdateInput() = 0;

    const JObject3DX& GetModel() const;
    const D3DVECTOR& GetPos() const;
    D3DVECTOR GetCenterPos() const;
    const XCollideBox& GetCollideBox() const;
    float GetYaw() const;
    LIVESTATE GetLiveState() const;
    JUMPSTATE GetJumpState() const;
    void UpdateMagicLevel();
    int BeingDamage() const;
    int HeroAbove() const;
    int CollisionCheck(const D3DVECTOR& position) const;
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox) const;
    int CollisionCheckY(float& desiredY, const XCollideBox& otherBox) const;
    void SetStartPos(const D3DVECTOR& startPos);
    void SetPos(const D3DVECTOR& position);
    void SetPosX(const float& x);
    void SetPosZ(const float& z);
    void SetPosY(const float& y);
    void SetHeroAbove(int value);
    void IncreaseLife();
    void IncreaseGold(int amount);
    void DecreaseGold(int amount);
    void IncreasePushX(const float& amount);
    void IncreasePushZ(const float& amount);
    void IncreasePushY(const float& amount);
    void Damage();
    void StartDying();
    void KnockBack(const D3DVECTOR& causePos);
    void Reset();
    void Render();
    void ProcessFrame(XHeroBase& otherHero);

protected:
    void _UpdateWorldMatrix();
    int _GetKeyDir() const;

    // Field order and offsets match MageBros.pdb (x86, 172 bytes total).
    int beingPushedByFloorFan;
    XGameObject* game;
    LIVESTATE liveState;
    JUMPSTATE jumpState;
    unsigned int localCounter;
    unsigned int walkCounter;
    D3DVECTOR startPos;
    D3DVECTOR pos;
    float yaw;
    float pitch;
    int wandOut;
    int heroAbove;
    int beingKnockBack;
    float knockBackDir;
    float knockBackSpeed;
    D3DVECTOR push;
    float verticalSpeed;
    float warpRotSpeed;
    int mpRecoveryCounter;
    int mpRecoveryFrames;
    int damageCounter;
    JObject3DX* bodyModel;
    JObject3DX* wandModel;
    XShadow* shadow;
    XCollideBox* collideBox;
    XHeroInput input;
};

class XHeroA : public XHeroBase {
public:
    explicit XHeroA(XGameObject* game);
    ~XHeroA() override;
    int IsHeroA() const override;

protected:
    void _UpdateInput() override;
};

class XHeroB : public XHeroBase {
public:
    explicit XHeroB(XGameObject* game);
    ~XHeroB() override;
    int IsHeroA() const override;

protected:
    void _UpdateInput() override;
};
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XHeroInput) == 44, "PDB XHeroInput");
static_assert(sizeof(XHeroBase) == 172, "PDB XHeroBase");
static_assert(sizeof(XHeroA) == 172, "PDB XHeroA");
static_assert(sizeof(XHeroB) == 172, "PDB XHeroB");
#endif

enum XShopItemType : int {
    SHOPITEM_SINGLE_WAND = 0, SHOPITEM_DOUBLE_WAND = 1,
    SHOPITEM_TRIPLE_WAND = 2, SHOPITEM_SINGLE_WAND_X = 3,
    SHOPITEM_DOUBLE_WAND_X = 4, SHOPITEM_TRIPLE_WAND_X = 5,
    SHOPITEM_HEAL_POTION = 6, SHOPITEM_MAGIC_POTION = 7
};
struct XShopItem {
    XShopItemType type;
    JSprite* pSprite;
    int price;
    int enabled;
};

class XShop {
public:
    enum STATE : int { NON=0, FADEIN=1, FADEOUT=2, PROCESS=3 };

    explicit XShop(XGameObject* game);
    virtual ~XShop();
    const STATE& GetState() const;
    void Reset();
    void Start(XHeroBase* hero);
    void ProcessFrame(unsigned long frameCount);
    void Render(IDirectDrawSurface7* surface);

private:
    void _UpdateInput();
    void _CheckEnabledItems();

    XGameObject* game;
    unsigned int localCounter;
    STATE state;
    XHeroBase* pHero;
    XShopItem shopItem[4];
    JSprite* bmpHealPotion;
    JSprite* bmpMagicPotion;
    JSprite* bmpDoubleWand;
    JSprite* bmpTripleWand;
    JSprite* bmpSingleWandX;
    JSprite* bmpDoubleWandX;
    JSprite* bmpTripleWandX;
    JSprite* bmpShopBoard;
    JSprite* bmpShopKeeper;
    JSprite* bmpExit;
    JSprite* bmpMageIconA;
    JSprite* bmpMageIconB;
    JSprite* cursor;
    JSprite* cursorSmall;
    JSprite* textWandA;
    JSprite* textWandB;
    JSprite* textMagicLevelA;
    JSprite* textMagicLevelB;
    JSprite* textWandNames;
    JNumber* numMagicLevel;
    JObject3D_Particle* back;
    int cursorPos;
    int keyRightPressed;
    int keyLeftPressed;
    int keyUpPressed;
    int keyDownPressed;
    int keyButtonPressed;
};
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XShopItem) == 16, "PDB XShopItem");
static_assert(sizeof(XShop) == 192, "PDB XShop");
#endif
class XShadowSimple {
public:
    // Layout and call contracts only; implementations are not in this block.
    XShadowSimple(const XShadowSimple&);
    XShadowSimple(XGameObject* game, float scale);
    virtual ~XShadowSimple();

    void SetPos(const D3DVECTOR& position);
    void SetPosXZ(const D3DVECTOR& position);
    void SetScale(float scale);
    void SetFloorLevel(int floorLevel);
    void Render();
    XShadowSimple& operator=(const XShadowSimple&);

private:
    XGameObject* game;
    D3DVECTOR pos;
    JObject3D_Shadow* shadow;
};

// PDB layout contract used by XEnemy_Ghost. The original shadow owns four
// projected shadow meshes; its implementation belongs to the map-object unit.
class XShadow {
public:
    XShadow(XGameObject* game, float size);
    virtual ~XShadow();

    void SetPos(const D3DVECTOR& position);
    void Render();

private:
    XGameObject* game;
    float size;
    D3DVECTOR pos;
    JObject3D_Shadow* shadow[4];
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XShadowSimple) == 24, "PDB XShadowSimple");
static_assert(sizeof(XShadow) == 40, "PDB XShadow");
#endif

class XStaticObjBase {
public:
    XStaticObjBase(XGameObject* game, const D3DVECTOR& position);
    virtual ~XStaticObjBase();

    const XCollideBox& GetCollideBox() const;
    int Enabled() const;
    int BlockFire() const;
    void SetEnabled(int enabled);
    void SetBlockFire(int blockFire);
    void SetFloorLevel(int floorLevel);
    virtual void CreateExtraCollideBox();
    virtual void Render();
    virtual void ProcessFrame();

protected:
    // Body not recovered yet.
    void _UpdateWorldMatrix();
    XGameObject* game;
    int enabled;
    int blockFire;
    unsigned int localCounter;
    D3DVECTOR pos;
    float yaw;
    float pitch;
    int floorLevel;
    JObject3DX* model;
    XShadowSimple* shadow;
    XCollideBox* collideBox;
};

class XStaticObjList {
public:
    explicit XStaticObjList(XGameObject* game);
    virtual ~XStaticObjList();

    XStaticObjBase* CreateObject(const D3DVECTOR& position, unsigned char type);
    XStaticObjBase* CreateFence(const D3DVECTOR& position, unsigned char type);
    XStaticObjBase* CreateCollideBox(const D3DVECTOR& position,
                                     float width, float height);
    XStaticObjBase* CreateCollideBox(const D3DVECTOR& position,
                                     const D3DVECTOR& size);
    XStaticObj_GenieLamp* CreateGenieLamp(const D3DVECTOR& position);

    void Empty();
    int CollisionCheck(const D3DVECTOR& position) const;
    int CollisionCheck_Fire(const D3DVECTOR& position) const;
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckY(float& desiredY, const XCollideBox& otherBox) const;
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XStaticObjBase* array[150];
};

class XStaticObj_CollideBox : public XStaticObjBase {
public:
    XStaticObj_CollideBox(XGameObject* game, const D3DVECTOR& position,
                          float width, float height);
    XStaticObj_CollideBox(XGameObject* game, const D3DVECTOR& position,
                          const D3DVECTOR& size);
    ~XStaticObj_CollideBox() override;
};

class XStaticObj_PotLarge : public XStaticObjBase {
public:
    XStaticObj_PotLarge(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_PotLarge() override;
    void CreateExtraCollideBox() override;
};

class XStaticObj_Pot : public XStaticObjBase {
public:
    XStaticObj_Pot(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Pot() override;
};

class XStaticObj_Barrel : public XStaticObjBase {
public:
    XStaticObj_Barrel(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Barrel() override;
};

class XStaticObj_Pillar : public XStaticObjBase {
public:
    XStaticObj_Pillar(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Pillar() override;
};

class XStaticObj_PillarSmall : public XStaticObjBase {
public:
    XStaticObj_PillarSmall(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_PillarSmall() override;
};

class XStaticObj_Tree : public XStaticObjBase {
public:
    XStaticObj_Tree(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Tree() override;
    void CreateExtraCollideBox() override;
};

class XStaticObj_Plant : public XStaticObjBase {
public:
    XStaticObj_Plant(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Plant() override;
};

class XStaticObj_Cannon : public XStaticObjBase {
public:
    XStaticObj_Cannon(XGameObject* game, const D3DVECTOR& position, int direction);
    ~XStaticObj_Cannon() override;
    void ProcessFrame() override;

private:
    int dir;
    float pitch;
};

class XStaticObj_CannonR : public XStaticObjBase {
public:
    enum MOVESTATE : int { ROTATE = 0, FIRE = 1 };
    XStaticObj_CannonR(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_CannonR() override;
    void CreateExtraCollideBox() override;
    void Render() override;
    void ProcessFrame() override;

private:
    MOVESTATE moveState;
    float yaw;
    float pitch;
    JObject3DX* base;
};

class XStaticObj_RocketLauncher : public XStaticObjBase {
public:
    XStaticObj_RocketLauncher(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_RocketLauncher() override;
    void ProcessFrame() override;
};

class XStaticObj_Shop : public XStaticObjBase {
public:
    XStaticObj_Shop(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_Shop() override;
    void ProcessFrame() override;
    void Render() override;

private:
    JObject3D_Rect* logo;
    D3DVECTOR checkPos;
    int heroAFinished;
    int heroBFinished;
};

class XStaticObj_Fence : public XStaticObjBase {
public:
    enum FENCETYPE : int {
        X_AXIS = 0, Z_AXIS = 1,
        CORNER1 = 2, CORNER2 = 3, CORNER3 = 4, CORNER4 = 5,
        CROSS1 = 6, CROSS2 = 7, CROSS3 = 8, CROSS4 = 9
    };
    XStaticObj_Fence(XGameObject* game, const D3DVECTOR& position,
                     FENCETYPE type);
    ~XStaticObj_Fence() override;
    void CreateExtraCollideBox() override;

private:
    FENCETYPE type;
};

class XStaticObj_GenieLamp : public XStaticObjBase {
public:
    enum MOVESTATE : int { NORMAL = 0, SHAKE = 1 };
    XStaticObj_GenieLamp(XGameObject* game, const D3DVECTOR& position);
    ~XStaticObj_GenieLamp() override;
    void ProcessFrame() override;
    MOVESTATE GetMoveState() const;
    const D3DVECTOR& GetHolePos() const;
    void StartShaking();

private:
    MOVESTATE moveState;
    D3DVECTOR holePos;
};

static_assert(sizeof(XShadowSimple) == 24, "PDB XShadowSimple");
static_assert(sizeof(XShadow) == 40, "PDB XShadow");
static_assert(sizeof(XStaticObjBase) == 56, "PDB XStaticObjBase");
static_assert(sizeof(XStaticObjList) == 608, "PDB XStaticObjList");
static_assert(sizeof(XStaticObj_CollideBox) == 56, "PDB XStaticObj_CollideBox");
static_assert(sizeof(XStaticObj_PotLarge) == 56, "PDB XStaticObj_PotLarge");
static_assert(sizeof(XStaticObj_Pot) == 56, "PDB XStaticObj_Pot");
static_assert(sizeof(XStaticObj_Barrel) == 56, "PDB XStaticObj_Barrel");
static_assert(sizeof(XStaticObj_Pillar) == 56, "PDB XStaticObj_Pillar");
static_assert(sizeof(XStaticObj_PillarSmall) == 56, "PDB XStaticObj_PillarSmall");
static_assert(sizeof(XStaticObj_Tree) == 56, "PDB XStaticObj_Tree");
static_assert(sizeof(XStaticObj_Plant) == 56, "PDB XStaticObj_Plant");
static_assert(sizeof(XStaticObj_Cannon) == 64, "PDB XStaticObj_Cannon");
static_assert(sizeof(XStaticObj_CannonR) == 72, "PDB XStaticObj_CannonR");
static_assert(sizeof(XStaticObj_RocketLauncher) == 56, "PDB XStaticObj_RocketLauncher");
static_assert(sizeof(XStaticObj_Shop) == 80, "PDB XStaticObj_Shop");
static_assert(sizeof(XStaticObj_Fence) == 60, "PDB XStaticObj_Fence");
static_assert(sizeof(XStaticObj_GenieLamp) == 72, "PDB XStaticObj_GenieLamp");
