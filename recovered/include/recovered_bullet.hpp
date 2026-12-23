#pragma once

#include "recovered_enemy.hpp"
#include "recovered_particle.hpp"

class XBulletBase {
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1 };

    XBulletBase(XGameObject* game, const D3DVECTOR& position);
    virtual ~XBulletBase();

    const LIVESTATE& GetState() const;
    int CollisionCheck_Fire(const XHeroFire& fire);
    virtual void Render();
    virtual void ProcessFrame();

protected:
    int _CollisionCheck_Hero(XHeroBase& hero);
    void _UpdateWorldMatrix();

    XGameObject* game;
    LIVESTATE liveState;
    unsigned int localCounter;
    D3DVECTOR pos;
    float yaw;
    float pitch;
    float radius;
    JObject3DX* model;
    XShadow* shadow;
    XCollideSphere* sphere;
};

class XBulletList {
public:
    explicit XBulletList(XGameObject* game);
    virtual ~XBulletList();

    void CreateCannonBall(const D3DVECTOR& position, int direction);
    void CreateCannonRBall(const D3DVECTOR& position, float direction);
    void CreateNeedleBall(const D3DVECTOR& position, float direction);
    void CreateRocket(const D3DVECTOR& position);
    void CreateFlame(const D3DVECTOR& position, float dirYaw, float dirPitch);
    void CreateWizardFire(const D3DVECTOR& position, float yaw);
    int CollisionCheck_Fire(const XHeroFire& fire);
    void Empty();
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XBulletBase* array[50];
};

class XBullet_Cannon : public XBulletBase {
public:
    XBullet_Cannon(XGameObject* game, const D3DVECTOR& position, int direction);
    ~XBullet_Cannon() override;
    void ProcessFrame() override;

private:
    int dir;
};

class XBullet_CannonRBall : public XBulletBase {
public:
    XBullet_CannonRBall(XGameObject* game, const D3DVECTOR& position,
                        float direction);
    ~XBullet_CannonRBall() override;
    void ProcessFrame() override;

private:
    float verticalSpeed;
};

class XBullet_NeedleBall : public XBulletBase {
public:
    XBullet_NeedleBall(XGameObject* game, const D3DVECTOR& position,
                        float direction);
    ~XBullet_NeedleBall() override;
    void ProcessFrame() override;

private:
    float speedFactor;
    float verticalSpeed;
    XHeroBase* targetHero;
};

class XBullet_Rocket : public XBulletBase {
public:
    enum SUBSTATE : int { MOVEUP = 0, LAUNCH = 1 };

    XBullet_Rocket(XGameObject* game, const D3DVECTOR& position);
    ~XBullet_Rocket() override;
    void ProcessFrame() override;

private:
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_Launch();

    SUBSTATE subState;
    float speed;
};

class XBullet_Flame : public XBulletBase {
public:
    enum SUBSTATE : int { MOVE = 0, STOP = 1 };

    XBullet_Flame(XGameObject* game, const D3DVECTOR& position,
                  float dirYaw, float dirPitch);
    ~XBullet_Flame() override;
    void Render() override;
    void ProcessFrame() override;

private:
    SUBSTATE subState;
    float speed;
    float dirYaw;
    float dirPitch;
    int frame;
    JObject3D_Particle* particle;
};

class XBullet_WizardFire : public XBulletBase {
public:
    XBullet_WizardFire(XGameObject* game, const D3DVECTOR& position, float yaw);
    ~XBullet_WizardFire() override;
    void ProcessFrame() override;

private:
    float speed;
    float scale;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XBulletBase) == 52, "PDB XBulletBase");
static_assert(sizeof(XBulletList) == 208, "PDB XBulletList");
static_assert(sizeof(XBullet_Cannon) == 56, "PDB XBullet_Cannon");
static_assert(sizeof(XBullet_CannonRBall) == 56, "PDB XBullet_CannonRBall");
static_assert(sizeof(XBullet_NeedleBall) == 64, "PDB XBullet_NeedleBall");
static_assert(sizeof(XBullet_Rocket) == 60, "PDB XBullet_Rocket");
static_assert(sizeof(XBullet_Flame) == 76, "PDB XBullet_Flame");
static_assert(sizeof(XBullet_WizardFire) == 60, "PDB XBullet_WizardFire");
#endif
