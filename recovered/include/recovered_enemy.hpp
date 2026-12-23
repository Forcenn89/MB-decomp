#pragma once

#include "recovered_map_object.hpp"
#include "recovered_camera.hpp"
#include "recovered_collidebox.hpp"
#include "recovered_coin.hpp"
#include "recovered_map.hpp"
#include "recovered_platform.hpp"
#include "recovered_spline.hpp"

class XEnemyBase;
class JObject3D_Particle;
class XHeroFire;
class XBoss_Dragon;
class XBoss_DragonBody;
class XBoss_Bird;
class XBoss_Wizard;
class XBoss_WizardBlade;
class XBoss_WizardWand;

class XBossBase {
    friend class XBoss_WizardBlade;
    friend class XBoss_WizardWand;
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1, DEAD = 2 };
    XBossBase(XGameObject* game, const D3DVECTOR& position);
    XBossBase(const XBossBase&);
    virtual ~XBossBase();
    virtual void Render();
    virtual void ProcessFrame();
    virtual int CollisionCheck_Fire(const XHeroFire& fire);
    const LIVESTATE& GetLiveState() const;
    const D3DVECTOR& GetPos() const;
    const int& GetHealthMain() const;
    int BossDefeated() const;

protected:
    virtual void _Damage();
    virtual void _CheckBattleStarted();
    void _SetPos(const D3DVECTOR& position);
    void _UpdateWorldMatrix();
    void _ProcessDamage();
    int _CollisionCheck_Hero(XHeroBase& hero);

    // Field order and offsets match the matching x86 PDB (120 bytes total).
    XGameObject* game;                  // 0x04
    LIVESTATE liveState;                // 0x08
    unsigned int localCounter;          // 0x0c
    D3DVECTOR startPos;                 // 0x10
    D3DVECTOR pos;                      // 0x1c
    float dir;                          // 0x28
    float roll;                         // 0x2c
    float pitch;                        // 0x30
    float yaw;                          // 0x34
    float scale;                        // 0x38
    int healthMain;                     // 0x3c
    int healthMainMax;                  // 0x40
    int healthSub;                      // 0x44
    int healthSubMax;                  // 0x48
    int frame;                          // 0x4c
    int damageCounter;                  // 0x50
    int damagable;                      // 0x54
    int battleStarted;                 // 0x58
    D3DVECTOR explodeCenterPos;         // 0x5c
    float explodeRadius;                // 0x68
    JObject3DX* model;                  // 0x6c
    XShadowSimple* shadow;              // 0x70
    XCollideBox* collideBox;            // 0x74
};

class XBoss_DragonBody : public XBossBase {
public:
    XBoss_DragonBody(XGameObject* game, XBoss_Dragon* head, int id);
    ~XBoss_DragonBody() override;
    void Render() override;
    void ProcessFrame() override;
    int CollisionCheck_Fire(const XHeroFire& fire) override;
    void StartDead();

    int ID;                             // 0x78
    XShadow* bodyShadow;                // 0x7c
    XBoss_Dragon* head;                 // 0x80
    XBoss_DragonBody* nextBody;          // 0x84
};

class XBoss_Dragon : public XBossBase {
public:
    enum MOVESTATE : int {
        NON = 0, SWIM1 = 1, SWIM2 = 2, FLOORWAVE1 = 3,
        FLOORWAVE2 = 4, FLOORSTRAIGHT1 = 5, FLOORSTRAIGHT2 = 6
    };
    enum FLAMESTATE : int { NONFLAME = 0, STARTFLAME = 1, DOFLAME = 2, ENDFLAME = 3 };

    XBoss_Dragon(XGameObject* game, const D3DVECTOR& pos);
    ~XBoss_Dragon() override;
    void Render() override;
    void ProcessFrame() override;
    int CollisionCheck_Fire(const XHeroFire& fire) override;

protected:
    void _CheckBattleStarted() override;

    void _InitFloorRefPos();
    void _InitSwimRefPos1();
    void _InitSwimRefPos2();
    void _CheckSplash(const D3DVECTOR& previous, const D3DVECTOR& next,
                      int playSound);
    D3DVECTOR _GetRandomCenterPos() const;
    void _StartFlame();
    void _EndFlame();
    void _ProcessFrame_Swim1();
    void _ProcessFrame_Swim2();
    void _ProcessFrame_FloorWave1();
    void _ProcessFrame_FloorWave2();
    void _ProcessFrame_FloorStraight1();
    void _ProcessFrame_FloorStraight2();

private:
    friend class XBoss_DragonBody;
    MOVESTATE moveState;                // 0x78
    FLAMESTATE flameState;              // 0x7c
    D3DVECTOR prevPos;                  // 0x80
    int swimCountDown;                  // 0x8c
    JSpline spline;                     // 0x90
    float travel;                       // 0xa4
    float travelSpeed;                  // 0xa8
    int flameCounter;                   // 0xac
    XShadow* bodyShadow;                // 0xb0
    XBoss_DragonBody* firstBody;         // 0xb4
    int recIndex;                       // 0xb8
    D3DVECTOR floorRefPos[11];          // 0xbc
    D3DVECTOR swimRefPos1[8];           // 0x140
    D3DVECTOR swimRefPos2[8];           // 0x1a0
    D3DVECTOR posRec[500];              // 0x200
    float yawRec[500];                  // 0x1970
    float pitchRec[500];                // 0x2140
};

class XBoss_Genie : public XBossBase {
public:
    enum MOVESTATE : int {
        NON = 0, HIDE = 1, STEAM = 2, APPEAR = 3,
        IDLE = 4, MOVE = 5, OPENMOUTH = 6, CLOSEMOUTH = 7, ATTACK = 8
    };
    enum MOVEDEST : int { CENTER = 0, LEFT = 1, RIGHT = 2 };
    enum ATTACKSTATE : int { ATTACK_NON = 0, ATTACK_ROTATE = 1, ATTACK_FIRE = 2 };

    XBoss_Genie(XGameObject* game, const D3DVECTOR& pos);
    XBoss_Genie(const XBoss_Genie&);
    ~XBoss_Genie() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _Damage() override;
    D3DVECTOR _GetMouthPos();
    void _UpdatePosY();
    void _ProcessFrame_Hide();
    void _ProcessFrame_Steam();
    void _ProcessFrame_Appear();
    void _ProcessFrame_Idle();
    void _ProcessFrame_Move();
    void _ProcessFrame_OpenMouth();
    void _ProcessFrame_CloseMouth();
    void _ProcessFrame_Attack();

private:
    MOVESTATE moveState;                // 0x78
    MOVEDEST moveDest;                  // 0x7c
    ATTACKSTATE attackState;            // 0x80
    float refPosY;                      // 0x84
    float destYaw;                      // 0x88
    D3DVECTOR destPos;                  // 0x8c
    unsigned int offsetCounter;         // 0x98
    unsigned int attackCounter;         // 0x9c
    int idleFrames;                     // 0xa0
    unsigned int fireCount;             // 0xa4
    XStaticObj_GenieLamp* genieLamp;    // 0xa8
};

class XBoss_Nest : public XBossBase {
public:
    enum MOVESTATE : int { WAIT = 0, SHAKE = 1 };
    XBoss_Nest(XGameObject* game, const D3DVECTOR& pos);
    ~XBoss_Nest() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _Damage() override;
    void _ProcessFrame_Shake();

private:
    MOVESTATE moveState;                // 0x78
    int currentBirdIndex;               // 0x7c
    float refPosY;                      // 0x80
    float rotSpeed;                     // 0x84
    XBoss_Bird* birdArray[40];           // 0x88
};

// PDB-aligned bird state machine used by XBoss_Nest.
class XBoss_Bird : public XBossBase {
public:
    enum MOVESTATE : int {
        WAIT = 0, GO = 1, ATTACK_HERO = 2,
        FLY_ABOVE_NEST = 3, BACK_TO_NEST = 4
    };
    XBoss_Bird(XGameObject* game, XBoss_Nest* nest);
    ~XBoss_Bird() override;
    void Render() override;
    void ProcessFrame() override;
    void StartAttack();
    void StartDead();

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Go();
    void _ProcessFrame_AttackHero();
    void _ProcessFrame_FlyAboveNest();
    void _ProcessFrame_BackToNest();
    void _LimitPosition_Wall(D3DVECTOR& position, float radius);
    void _LimitPosition_Floor(D3DVECTOR& position, float radius);
    void _UpdateTargetPos_Hero();
    void _UpdateTargetPos_Nest();

private:
    MOVESTATE moveState;                // 0x78
    XBoss_Nest* nest;                   // 0x7c
    XShadow* bodyShadow;                // 0x80
    JSpline spline;                     // 0x84
    unsigned int birdCounter;           // 0x98
    float travel;                       // 0x9c
    float travelSpeed;                  // 0xa0
    D3DVECTOR targetPos;                // 0xa4
    int chirpTimer;                     // 0xb0
};

class XBoss_Wizard : public XBossBase {
public:
    enum MOVESTATE : int {
        NON = 0, HIDE = 1, APPEAR = 2, BLADE = 3,
        WAND = 4, MOVEIN = 5, MOVEOUT = 6, ROTATE = 7
    };
    enum ROTATESTATE : int {
        GET_FASTER = 0, GET_CLOSER = 1, STAY = 2,
        GET_FURTHER = 3, GET_SLOWER = 4, STOP = 5
    };
    enum POSSTATE : int {
        CENTER = 0, LEFT = 1, RIGHT = 2,
        LEFT_CENTER = 3, RIGHT_CENTER = 4,
        UP_CENTER = 5, DOWN_CENTER = 6
    };

    XBoss_Wizard(XGameObject* game, const D3DVECTOR& pos);
    ~XBoss_Wizard() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _UpdatePosY();
    void _PlayRotateSound(float previousAngle, float currentAngle);
    void _ProcessFrame_Hide();
    void _ProcessFrame_Appear();
    void _ProcessFrame_Blade();
    void _ProcessFrame_Wand();
    void _ProcessFrame_MoveIn();
    void _ProcessFrame_MoveOut();
    void _ProcessFrame_Rotate();

private:
    D3DVECTOR GetRefPos(POSSTATE state);

    MOVESTATE moveState;
    ROTATESTATE rotateState;
    POSSTATE posState;
    XShadow* bodyShadow;
    XBoss_WizardBlade* blade;
    XBoss_WizardWand* wand;
    D3DVECTOR toPos;
    D3DVECTOR fromPos;
    float rotateAngle;
    float rotateSpeed;
    float rotateRadius;
    unsigned int subLocalCounter;
    unsigned int offsetCounter;
    int roarSoundPlayed;
};

class XBoss_WizardBlade : public XBossBase {
public:
    enum MOVESTATE : int {
        NON = 0, APPEAR = 1, ROTATE_FASTER = 2,
        ROTATE_STABLE = 3, ROTATE_SLOWER = 4, DISAPPEAR = 5
    };

    XBoss_WizardBlade(XGameObject* game, XBoss_Wizard* parent);
    ~XBoss_WizardBlade() override;
    void ProcessFrame() override;
    void Start(int windDir);

protected:
    void _UpdatePosAndYaw();
    void _PushHero(XHeroBase* hero);
    void _ProcessFrame_Appear();
    void _ProcessFrame_RotateFaster();
    void _ProcessFrame_RotateStable();
    void _ProcessFrame_RotateSlower();
    void _ProcessFrame_Disappear();

private:
    int windDir;
    XBoss_Wizard* parent;
    MOVESTATE moveState;
    float rotateSpeed;
};

class XBoss_WizardWand : public XBossBase {
public:
    enum MOVESTATE : int {
        NON = 0, APPEAR = 1, STICK_OUT = 2,
        STICK_IN = 3, ATTACK = 4, DISAPPEAR = 5
    };

    XBoss_WizardWand(XGameObject* game, XBoss_Wizard* parent);
    ~XBoss_WizardWand() override;
    void ProcessFrame() override;
    void Start(int wandDir);

protected:
    D3DVECTOR GetFirePos() const;
    void _UpdatePosAndYaw();
    void _ProcessFrame_Appear();
    void _ProcessFrame_StickOut();
    void _ProcessFrame_StickIn();
    void _ProcessFrame_Attack();
    void _ProcessFrame_Disappear();

private:
    XBoss_Wizard* parent;
    MOVESTATE moveState;
    int wandDir;
    int fireTimer;
};

class XHeroFire {
public:
    enum STATE : int { NON = 0, MOVE = 1 };

    XHeroFire(XGameObject* game, const D3DVECTOR& pos, float angle,
              XHeroBase* ownerHero, int large);
    virtual ~XHeroFire();
    const STATE& GetState() const;
    const float& GetRadius() const;
    const D3DVECTOR& GetPos() const;
    XHeroBase* GetOwnerHero() const;
    void Render(const D3DMATRIX& viewMatrix);
    virtual void ProcessFrame();

protected:
    XGameObject* game;
    XHeroBase* ownerHero;
    unsigned int localTime;
    STATE state;
    D3DVECTOR pos;
    float angle;
    float verticalSpeed;
    float radius;
    int large;
    XCollideSphere* sphere;
    JObject3D_Particle* particle;
};

class XHeroFireList {
public:
    explicit XHeroFireList(XGameObject* game);
    virtual ~XHeroFireList();
    void CreateFire(XHeroBase* hero);
    void Create8Way(XHeroBase* hero);
    void Empty();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);

protected:
    int GetNullIndex() const;
    void _CreateFire_Normal(XHeroBase* hero, float angle, int large);
    void _CreateFire_Chase(XHeroBase* hero, float angle, int large);
    void _WandNormal(XHeroBase* hero);
    void _WandNormal2(XHeroBase* hero);
    void _WandNormal3(XHeroBase* hero);
    void _WandChase(XHeroBase* hero);
    void _WandChase2(XHeroBase* hero);
    void _WandChase3(XHeroBase* hero);

private:
    XGameObject* game;
    XHeroFire* fireArray[30];
};

class XHeroFire_Chase : public XHeroFire {
public:
    XHeroFire_Chase(XGameObject* game, const D3DVECTOR& pos, float angle,
                    XHeroBase* ownerHero, int large);
    ~XHeroFire_Chase() override;
    void ProcessFrame() override;

private:
    XEnemyBase* targetEnemy;
    XBossBase* targetBoss;
};

class XTorch {
public:
    XTorch(XGameObject* game, const D3DVECTOR& position, int large);
    virtual ~XTorch();

    int CollisionCheck_Fire(const XHeroFire& fire);
    void SetFloorLevel(int floorLevel);
    void Render();
    void ProcessFrame();

protected:
    int _CollisionCheck_Hero(XHeroBase& hero);
    void _TurnOnFire();

private:
    XGameObject* game;
    unsigned int localCounter;
    int large;
    D3DVECTOR pos;
    int floorLevel;
    D3DVECTOR fireSpawnPos;
    D3DVECTOR fireCheckPos;
    float fireCheckRadius;
    float heroCheckRadius;
    int fireOn;
    JObject3DX* model;
    XShadowSimple* shadow;
    XCollideSphere* sphere;
};

class XTorchList {
public:
    explicit XTorchList(XGameObject* game);
    virtual ~XTorchList();

    int GetNumTorch() const;
    int GetLitTorch() const;
    XTorch* CreateTorch(const D3DVECTOR& position, int large);
    void Empty();
    int CollisionCheck_Fire(const XHeroFire& fire);
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XTorch* array[30];
    int numTorch;
    int litTorch;
};

class XCandle {
public:
    XCandle(XGameObject* game, const D3DVECTOR& position);
    virtual ~XCandle();

    const XCollideBox& GetCollideBox() const;
    void Render();
    void ProcessFrame();

protected:
    XGameObject* game;
    unsigned int localCounter;
    D3DVECTOR pos;
    D3DVECTOR firePos;
    JObject3DX* model;
    XCollideBox* collideBox;
};

class XCandleList {
public:
    explicit XCandleList(XGameObject* game);
    virtual ~XCandleList();

    XCandle* CreateCandle(const D3DVECTOR& position);
    void Empty();
    int CollisionCheck(const D3DVECTOR& position) const;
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
    XCandle* array[30];
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XTorch) == 80, "PDB XTorch");
static_assert(sizeof(XTorchList) == 136, "PDB XTorchList");
static_assert(sizeof(XCandle) == 44, "PDB XCandle");
static_assert(sizeof(XCandleList) == 128, "PDB XCandleList");
static_assert(sizeof(XBossBase) == 120, "PDB XBossBase");
static_assert(sizeof(XBoss_DragonBody) == 136, "PDB XBoss_DragonBody");
static_assert(sizeof(XBoss_Dragon) == 10512, "PDB XBoss_Dragon");
static_assert(sizeof(XBoss_Genie) == 172, "PDB XBoss_Genie");
static_assert(sizeof(XBoss_Nest) == 296, "PDB XBoss_Nest");
static_assert(sizeof(XBoss_Bird) == 180, "PDB XBoss_Bird");
static_assert(sizeof(XBoss_Wizard) == 192, "PDB XBoss_Wizard");
static_assert(sizeof(XBoss_WizardBlade) == 136, "PDB XBoss_WizardBlade");
static_assert(sizeof(XBoss_WizardWand) == 136, "PDB XBoss_WizardWand");
#endif

class XEnemyBase {
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1, DEAD = 2 };
    enum SIZETYPE : int { SMALL = 0, KING = 1, QUEEN = 2 };

    XEnemyBase(XGameObject* game, int OID, const D3DVECTOR& pos,
               SIZETYPE sizeType);
    virtual ~XEnemyBase();

    const int& GetOID() const;
    const LIVESTATE& GetLiveState() const;
    const XCollideBox& GetCollideBox() const;
    const D3DVECTOR& GetPos() const;
    int Damagable() const;
    int Chasable() const;
    int Collidable() const;
    SIZETYPE GetSizeType() const;
    int GetFloorLevel() const;
    void SetFloorLevel(int floorLevel);
    int CollisionCheck_Fire(const XHeroFire& fire);
    virtual void Render();
    virtual void ProcessFrame();

protected:
    virtual void _Damage(const D3DVECTOR& damagePos);
    int _CollisionCheck_Hero(XHeroBase& hero);
    void _UpdateWorldMatrix();
    int _UpdatePosX(float& desiredX);
    int _UpdatePosZ(float& desiredZ);
    int _UpdatePosY(float& desiredY);
    void _SetPos(const D3DVECTOR& pos);
    void _SetPosX(const float& x);
    void _SetPosZ(const float& z);
    void _SetPosY(const float& y);
    D3DVECTOR _GenerateRandomPos() const;
    D3DVECTOR _GenerateBehindPos() const;

    XGameObject* game;
    int OID;
    SIZETYPE sizeType;
    LIVESTATE liveState;
    unsigned int localCounter;
    D3DVECTOR startPos;
    D3DVECTOR pos;
    float dir;
    float roll;
    float pitch;
    float yaw;
    int health;
    int floorLevel;
    int frame;
    int damageCounter;
    int damagable;
    int chasable;
    int collidable;
    int noCollisionWhenHeroDamaged;
    float verticalSpeed;
    JObject3DX* model;
    XShadowSimple* shadow;
    XCollideBox* collideBox;
};

class XEnemyList {
public:
    explicit XEnemyList(XGameObject* game);
    virtual ~XEnemyList();

    XEnemyBase* CreateEnemy(const D3DVECTOR& pos, unsigned char type);
    XEnemyBase* GetClosestEnemy(const D3DVECTOR& pos,
                                float visibleRange) const;
    void Empty();
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox,
                       int ignoreY) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox,
                       int ignoreY) const;
    int CollisionCheckX(float& desiredX, const XEnemyBase& enemy) const;
    int CollisionCheckZ(float& desiredZ, const XEnemyBase& enemy) const;
    int CollisionCheck_Fire(const XHeroFire& fire);
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XEnemyBase* enemyArray[110];
    int lastOID;
};

class XEnemy_Slime : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WAIT = 2, JUMP = 3,
                           LONGWAIT = 4 };

    XEnemy_Slime(XGameObject* game, int OID, const D3DVECTOR& pos,
                 SIZETYPE sizeType);
    ~XEnemy_Slime() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();
    void _ProcessFrame_Wait();
    void _ProcessFrame_Jump();
    void _ProcessFrame_LongWait();

private:
    MOVESTATE moveState;
    int countdown_LongWait;
    int countdown_Jump;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Bee : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1 };

    XEnemy_Bee(XGameObject* game, int OID, const D3DVECTOR& pos,
               SIZETYPE sizeType);
    ~XEnemy_Bee() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();

private:
    MOVESTATE moveState;
    float startPosY;
    unsigned int beeCounter;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Squid : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, JUMP = 2, WAIT = 3 };

    XEnemy_Squid(XGameObject* game, int OID, const D3DVECTOR& pos,
                 SIZETYPE sizeType);
    ~XEnemy_Squid() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();
    void _ProcessFrame_Jump();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    D3DVECTOR prevPosForWalk;
    int turnAround;
    unsigned int waitFrames;
};

class XEnemy_Wallaby : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, HOP = 1, WAIT = 2 };

    XEnemy_Wallaby(XGameObject* game, int OID, const D3DVECTOR& pos,
                   SIZETYPE sizeType);
    ~XEnemy_Wallaby() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Hop();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int countdownHop;
    int chaseHero;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForHop;
};

class XEnemy_Mushroom : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, HOP = 1, WAIT = 2 };

    XEnemy_Mushroom(XGameObject* game, int OID, const D3DVECTOR& pos,
                    SIZETYPE sizeType);
    ~XEnemy_Mushroom() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Hop();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int countdownHop;
    int chaseHero;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForHop;
};

class XEnemy_Turtle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WAIT = 2, SHIELD = 3 };

    XEnemy_Turtle(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Turtle() override;
    void ProcessFrame() override;

protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _ProcessFrame_Walk();
    void _ProcessFrame_Wait();
    void _ProcessFrame_Shield();

private:
    MOVESTATE moveState;
    unsigned int walkCounter;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Kiwi : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WALK = 2, RUN = 3 };

    XEnemy_Kiwi(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Kiwi() override;
    void ProcessFrame() override;

protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _ProcessFrame_Wait();
    void _ProcessFrame_Walk();
    void _ProcessFrame_Run();
    int _IsHeroClose();

private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int turnAround;
    unsigned int chaseHeroCount;
    D3DVECTOR targetPos;
    D3DVECTOR prevPos;
};

class XEnemy_Ghost : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WARNING = 2,
                           ATTACK = 3, FLINCH = 4 };

    XEnemy_Ghost(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Ghost() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _UpdatePosX_Ghost(float& desiredX);
    void _UpdatePosZ_Ghost(float& desiredZ);
    void _ProcessFrame_Walk();
    void _ProcessFrame_Warning();
    void _ProcessFrame_Attack();
    void _ProcessFrame_Flinch();

private:
    XShadow* ghostShadow;
    MOVESTATE moveState;
    D3DVECTOR ghostPos;
    D3DVECTOR damagePos;
    unsigned int offsetCounter;
    unsigned int startAttackTimer;
    int turnAround;
    float offsetY;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
    float flinchSpeed;
};

class XEnemy_Fish : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, SWIM1 = 1, SWIM2 = 2,
                           JUMP1 = 3, JUMP2 = 4 };

    XEnemy_Fish(XGameObject* game, int OID, const D3DVECTOR& pos, int typeA);
    ~XEnemy_Fish() override;
    void ProcessFrame() override;

protected:
    D3DVECTOR GetPosAtAngle(float angle) const;
    void _ProcessFrame_Swim1();
    void _ProcessFrame_Swim2();
    void _ProcessFrame_Jump();

private:
    MOVESTATE moveState;
    int typeA;
    float posAngle;
    float jumpTravel;
    unsigned int walkCounter;
    int jumpReadyTimer;
    D3DVECTOR jumpStart;
    D3DVECTOR jumpEnd;
    int clockwise;
};

class XEnemy_Hammer : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, MOVEUP = 2, MOVEDOWN = 3,
                           ALERT = 4, ATTACK_START = 5, ATTACK_WAIT = 6,
                           ATTACK_END = 7, BEHIND_START = 8,
                           BEHIND_WAIT = 9, BEHIND_END = 10 };

    XEnemy_Hammer(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Hammer() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();
    void _ProcessFrame_Alert();
    void _ProcessFrame_AttackStart();
    void _ProcessFrame_AttackWait();
    void _ProcessFrame_AttackEnd();
    void _ProcessFrame_BehindStart();
    void _ProcessFrame_BehindWait();
    void _ProcessFrame_BehindEnd();

private:
    MOVESTATE moveState;
    JObject3DX* hammerBase;
};

class XEnemy_NeedleFan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };

    XEnemy_NeedleFan(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_NeedleFan() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Rotate();

private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
};

class XEnemy_Needle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WAIT2 = 2,
                           MOVEUP = 3, MOVEDOWN = 4 };

    XEnemy_Needle(XGameObject* game, int OID, const D3DVECTOR& pos,
                  int movable);
    ~XEnemy_Needle() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Wait2();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();

private:
    MOVESTATE moveState;
    int movable;
};

class XEnemy_JumpNeedle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WAIT2 = 2,
                           MOVEUP = 3, MOVEDOWN = 4 };

    XEnemy_JumpNeedle(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_JumpNeedle() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Wait2();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();

private:
    MOVESTATE moveState;
    int movable;
    D3DVECTOR checkPos;
};

class XEnemy_Fan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };

    XEnemy_Fan(XGameObject* game, int OID, const D3DVECTOR& pos, int dir);
    ~XEnemy_Fan() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Rotate();
    void _PushHero(XHeroBase* hero);

private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
    int dir;
};

class XEnemy_FloorFan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };

    XEnemy_FloorFan(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_FloorFan() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Rotate();
    void _PushHero(XHeroBase* hero);

private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
};

class XEnemy_Stalactite : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, DROP = 2, STAY = 3 };

    XEnemy_Stalactite(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Stalactite() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Drop();
    void _ProcessFrame_Stay();

private:
    MOVESTATE moveState;
    float verticalSpeed;
};

class XEnemy_FenceDoor : public XEnemyBase {
public:
    enum TYPE : int { X_AXIS = 0, Z_AXIS = 1 };

    XEnemy_FenceDoor(XGameObject* game, int OID, const D3DVECTOR& pos,
                     TYPE type);
    ~XEnemy_FenceDoor() override;
    void ProcessFrame() override;

private:
    TYPE type;
    XStaticObjBase* collideBoxForHero;
};

class XEnemy_Barrel : public XEnemyBase {
public:
    XEnemy_Barrel(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Barrel() override;
    void ProcessFrame() override;

private:
    XStaticObjBase* collideBoxForHero;
};

class XEnemy_NeedleBall : public XEnemyBase {
public:
    enum TYPE : int { X_AXIS = 0, Z_AXIS = 1 };

    XEnemy_NeedleBall(XGameObject* game, int OID, const D3DVECTOR& pos,
                      TYPE type);
    ~XEnemy_NeedleBall() override;
    void ProcessFrame() override;

private:
    TYPE type;
    float moveSpeed;
    float rotSpeed;
};

float RandomAngleInRange(float currentAngle, float range);

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XEnemyBase) == 112, "PDB XEnemyBase");
static_assert(sizeof(XEnemyList) == 452, "PDB XEnemyList");
static_assert(sizeof(XEnemy_Slime) == 136, "PDB XEnemy_Slime");
static_assert(sizeof(XEnemy_Bee) == 152, "PDB XEnemy_Bee");
static_assert(sizeof(XEnemy_Squid) == 136, "PDB XEnemy_Squid");
static_assert(sizeof(XEnemy_Wallaby) == 156, "PDB XEnemy_Wallaby");
static_assert(sizeof(XEnemy_Mushroom) == 156, "PDB XEnemy_Mushroom");
static_assert(sizeof(XEnemy_Turtle) == 148, "PDB XEnemy_Turtle");
static_assert(sizeof(XEnemy_Kiwi) == 152, "PDB XEnemy_Kiwi");
static_assert(sizeof(XEnemy_Ghost) == 188, "PDB XEnemy_Ghost");
static_assert(sizeof(XEnemy_Fish) == 164, "PDB XEnemy_Fish");
static_assert(sizeof(XEnemy_Hammer) == 120, "PDB XEnemy_Hammer");
static_assert(sizeof(XEnemy_NeedleFan) == 120, "PDB XEnemy_NeedleFan");
static_assert(sizeof(XEnemy_Needle) == 120, "PDB XEnemy_Needle");
static_assert(sizeof(XEnemy_JumpNeedle) == 132, "PDB XEnemy_JumpNeedle");
static_assert(sizeof(XEnemy_Fan) == 124, "PDB XEnemy_Fan");
static_assert(sizeof(XEnemy_FloorFan) == 120, "PDB XEnemy_FloorFan");
static_assert(sizeof(XEnemy_Stalactite) == 120, "PDB XEnemy_Stalactite");
static_assert(sizeof(XEnemy_FenceDoor) == 120, "PDB XEnemy_FenceDoor");
static_assert(sizeof(XEnemy_Barrel) == 116, "PDB XEnemy_Barrel");
static_assert(sizeof(XEnemy_NeedleBall) == 124, "PDB XEnemy_NeedleBall");
#endif
