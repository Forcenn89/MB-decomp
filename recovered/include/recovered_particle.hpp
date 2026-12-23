#pragma once

#include "recovered_object3d.hpp"

class XParticleBase {
public:
    enum STATE : int { NON = 0, NORMAL = 1 };

    XParticleBase(XGameObject* game, const D3DVECTOR& position);
    virtual ~XParticleBase();
    const STATE& GetState() const;
    virtual void Render(const D3DMATRIX& viewMatrix);
    virtual void ProcessFrame();

protected:
    XGameObject* game;
    unsigned int localCounter;
    STATE state;
    D3DVECTOR pos;
    int billboard;
    JObject3D_Rect* particle;
};

class XParticleList {
public:
    explicit XParticleList(XGameObject* game);
    virtual ~XParticleList();
    void CreateEnemyExplode(const D3DVECTOR& position, int large);
    void CreateBulletExplode(const D3DVECTOR& position);
    void CreateHeroFireSmoke(const D3DVECTOR& position, int typeA, int large);
    void CreateHeroFireFlash(const D3DVECTOR& position, int typeA, int large);
    void CreateWizardFireFlash(const D3DVECTOR& position);
    void CreateHeroWarpPhoton(int typeA);
    void CreateTorchFire1(const D3DVECTOR& position);
    void CreateTorchFire2(const D3DVECTOR& position);
    void CreateCandleFire1(const D3DVECTOR& position);
    void CreateCandleFire2(const D3DVECTOR& position);
    void CreateWaterWave(const D3DVECTOR& position, int large, int playSound);
    void CreateWarpRing(const D3DVECTOR& position);
    void CreateSmoke(const D3DVECTOR& position);
    void CreateLampSteam(const D3DVECTOR& position);
    void CreateGetCoinEffect(const D3DVECTOR& position);
    void CreateLandEffect(const D3DVECTOR& position);
    void CreateHammerEffect(const D3DVECTOR& position);
    void Empty();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);

protected:
    int GetNullIndex();

private:
    XGameObject* game;
    unsigned short _arrayPointer;
    XParticleBase* particleArray[300];
};

class XParticle_EnemyExplode : public XParticleBase {
public:
    XParticle_EnemyExplode(XGameObject*, const D3DVECTOR&, int large);
    ~XParticle_EnemyExplode() override;
    void ProcessFrame() override;
};
class XParticle_BulletExplode : public XParticleBase {
public:
    XParticle_BulletExplode(XGameObject*, const D3DVECTOR&);
    ~XParticle_BulletExplode() override;
    void ProcessFrame() override;
};
class XParticle_HeroFireSmoke : public XParticleBase {
public:
    XParticle_HeroFireSmoke(XGameObject*, const D3DVECTOR&, int typeA, int large);
    ~XParticle_HeroFireSmoke() override;
    void ProcessFrame() override;
private:
    float alpha;
};
class XParticle_HeroFireFlash : public XParticleBase {
public:
    XParticle_HeroFireFlash(XGameObject*, const D3DVECTOR&, int typeA, int large);
    ~XParticle_HeroFireFlash() override;
    void ProcessFrame() override;
private:
    void _SetTextureRandomly();
    float alpha;
};
class XParticle_WizardFireFlash : public XParticleBase {
public:
    XParticle_WizardFireFlash(XGameObject*, const D3DVECTOR&);
    ~XParticle_WizardFireFlash() override;
    void ProcessFrame() override;
private:
    void _SetTextureRandomly();
    float alpha;
};
class XParticle_HeroWarpPhoton : public XParticleBase {
public:
    XParticle_HeroWarpPhoton(XGameObject*, int typeA);
    ~XParticle_HeroWarpPhoton() override;
    void ProcessFrame() override;
private:
    void _UpdatePosition();
    int typeA;
    float anglePos, heightOffset, distToHero, distFactor;
    float rotSpeed, rotSpeedFactor, alpha;
};
class XParticle_TorchFire1 : public XParticleBase {
public:
    XParticle_TorchFire1(XGameObject*, const D3DVECTOR&);
    ~XParticle_TorchFire1() override;
    void ProcessFrame() override;
private:
    void _SetRandomSize();
    float prevScale;
};
class XParticle_TorchFire2 : public XParticleBase {
public:
    XParticle_TorchFire2(XGameObject*, const D3DVECTOR&);
    ~XParticle_TorchFire2() override;
    void ProcessFrame() override;
private:
    float alpha;
};
class XParticle_CandleFire1 : public XParticleBase {
public:
    XParticle_CandleFire1(XGameObject*, const D3DVECTOR&);
    ~XParticle_CandleFire1() override;
    void ProcessFrame() override;
private:
    void _SetRandomSize();
    float prevScale;
};
class XParticle_CandleFire2 : public XParticleBase {
public:
    XParticle_CandleFire2(XGameObject*, const D3DVECTOR&);
    ~XParticle_CandleFire2() override;
    void ProcessFrame() override;
private:
    float alpha;
};
class XParticle_WaterWave : public XParticleBase {
public:
    XParticle_WaterWave(XGameObject*, const D3DVECTOR&, int large, int playSound);
    ~XParticle_WaterWave() override;
    void ProcessFrame() override;
private:
    float scale, scaleIncr, alpha;
};
class XParticle_WarpRing : public XParticleBase {
public:
    XParticle_WarpRing(XGameObject*, const D3DVECTOR&);
    ~XParticle_WarpRing() override;
    void ProcessFrame() override;
private:
    float scale, scaleIncr, alpha;
};
class XParticle_LandEffect : public XParticleBase {
public:
    XParticle_LandEffect(XGameObject*, const D3DVECTOR&);
    ~XParticle_LandEffect() override;
    void ProcessFrame() override;
private:
    float scale, scaleIncr, alpha;
};
class XParticle_HammerEffect : public XParticleBase {
public:
    XParticle_HammerEffect(XGameObject*, const D3DVECTOR&);
    ~XParticle_HammerEffect() override;
    void ProcessFrame() override;
private:
    float scale, scaleIncr, alpha;
};
class XParticle_GetCoinParticle : public XParticleBase {
public:
    XParticle_GetCoinParticle(XGameObject*, const D3DVECTOR&, const D3DVECTOR& direction);
    ~XParticle_GetCoinParticle() override;
    void ProcessFrame() override;
private:
    D3DVECTOR dir;
    float alpha;
};
class XParticle_Smoke : public XParticleBase {
public:
    XParticle_Smoke(XGameObject*, const D3DVECTOR&);
    ~XParticle_Smoke() override;
    void ProcessFrame() override;
private:
    float scaleIncr, alpha;
};
class XParticle_LampSteam : public XParticleBase {
public:
    XParticle_LampSteam(XGameObject*, const D3DVECTOR&);
    ~XParticle_LampSteam() override;
    void ProcessFrame() override;
private:
    float scaleIncr, alpha;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XParticleBase) == 36, "PDB XParticleBase");
static_assert(sizeof(XParticleList) == 1212, "PDB XParticleList");
static_assert(sizeof(XParticle_EnemyExplode) == 36, "PDB XParticle_EnemyExplode");
static_assert(sizeof(XParticle_BulletExplode) == 36, "PDB XParticle_BulletExplode");
static_assert(sizeof(XParticle_HeroFireSmoke) == 40, "PDB XParticle_HeroFireSmoke");
static_assert(sizeof(XParticle_HeroFireFlash) == 40, "PDB XParticle_HeroFireFlash");
static_assert(sizeof(XParticle_WizardFireFlash) == 40, "PDB XParticle_WizardFireFlash");
static_assert(sizeof(XParticle_HeroWarpPhoton) == 68, "PDB XParticle_HeroWarpPhoton");
static_assert(sizeof(XParticle_TorchFire1) == 40, "PDB XParticle_TorchFire1");
static_assert(sizeof(XParticle_TorchFire2) == 40, "PDB XParticle_TorchFire2");
static_assert(sizeof(XParticle_CandleFire1) == 40, "PDB XParticle_CandleFire1");
static_assert(sizeof(XParticle_CandleFire2) == 40, "PDB XParticle_CandleFire2");
static_assert(sizeof(XParticle_WaterWave) == 48, "PDB XParticle_WaterWave");
static_assert(sizeof(XParticle_WarpRing) == 48, "PDB XParticle_WarpRing");
static_assert(sizeof(XParticle_LandEffect) == 48, "PDB XParticle_LandEffect");
static_assert(sizeof(XParticle_HammerEffect) == 48, "PDB XParticle_HammerEffect");
static_assert(sizeof(XParticle_GetCoinParticle) == 52, "PDB XParticle_GetCoinParticle");
static_assert(sizeof(XParticle_Smoke) == 44, "PDB XParticle_Smoke");
static_assert(sizeof(XParticle_LampSteam) == 44, "PDB XParticle_LampSteam");
#endif

