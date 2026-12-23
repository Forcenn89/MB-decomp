#pragma once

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
    friend struct BossReferenceAccess;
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
    friend struct BossReferenceAccess;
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

