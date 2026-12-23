#pragma once

#include "recovered_map_object.hpp"
#include "recovered_collidebox.hpp"

class JObject3DX;
class JObject3D_Shadow;

// Layout and call contract from the matching PDB. The implementation is in
// the map-object module; XPlatformBase owns one instance.
class XShadowOnPlatform {
public:
    explicit XShadowOnPlatform(XGameObject* game);
    virtual ~XShadowOnPlatform();
    void SetPlatformBoxPtr(XCollideBox* platformBox);
    void Render();

private:
    void RenderShadow(XHeroBase* hero, JObject3D_Shadow* shadow);
    XGameObject* game;
    XCollideBox* pPlatformBox;
    JObject3D_Shadow* shadow[2];
};

class XPlatformBase {
public:
    XPlatformBase(XGameObject* game, int OID, const D3DVECTOR& pos);
    virtual ~XPlatformBase();

    const int& GetOID() const;
    const int& GetFloorLevel() const;
    const XCollideBox& GetCollideBox() const;
    void SetFloorLevel(int floorLevel);
    void SetHeroAAbove(int value);
    void SetHeroBAbove(int value);
    virtual void Render();
    virtual void ProcessFrame() = 0;

protected:
    void _UpdateWorldMatrix();
    void _UpdatePosX(float& desiredX, int& collideWithMap);
    void _UpdatePosZ(float& desiredZ, int& collideWithMap);
    void _SetPosX(const float& x);
    void _SetPosZ(const float& z);
    void _SetPosY(const float& y);
    void _CollisionCheckY_Hero();
    void _PushHeroX(const float& amount);
    void _PushHeroZ(const float& amount);
    void _PushHeroY(const float& amount);

    XGameObject* game;
    int OID;
    unsigned int localCounter;
    D3DVECTOR startPos;
    D3DVECTOR pos;
    int floorLevel;
    float moveSpeed;
    int heroAAbove;
    int heroBAbove;
    JObject3DX* model;
    XCollideBox* collideBox;
    XShadowOnPlatform* shadowOnPlatform;
};

class XPlatformList {
public:
    explicit XPlatformList(XGameObject* game);
    virtual ~XPlatformList();

    XPlatformBase* CreatePlatform(const D3DVECTOR& pos, unsigned char type);
    void Empty();
    int CollisionCheck(const D3DVECTOR& pos) const;
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckY(float& desiredY, const XCollideBox& otherBox);
    int CollisionCheckX(float& desiredX, const XPlatformBase& platform) const;
    int CollisionCheckZ(float& desiredZ, const XPlatformBase& platform) const;
    XPlatformBase* GetLastCollidePlatform() const;
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XPlatformBase* array[35];
    XPlatformBase* lastCollidePlatform;
    int lastOID;
};

class XPlatform_Elevator : public XPlatformBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, MOVEUP = 2, MOVEDOWN = 3 };

    XPlatform_Elevator(XGameObject* game, int OID, const D3DVECTOR& pos,
                       int upOnly);
    ~XPlatform_Elevator() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();

private:
    MOVESTATE moveState;
    JObject3DX* baseModel;
    int upOnly;
    float verticalSpeed;
    float minPosY;
};

class XPlatform_AutoX : public XPlatformBase {
public:
    XPlatform_AutoX(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XPlatform_AutoX() override;
    void ProcessFrame() override;

private:
    int increasingPos;
};

class XPlatform_AutoZ : public XPlatformBase {
public:
    XPlatform_AutoZ(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XPlatform_AutoZ() override;
    void ProcessFrame() override;

private:
    int increasingPos;
};

class XPlatform_RightOnly : public XPlatformBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, MOVE = 2, STOP = 3 };

    XPlatform_RightOnly(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XPlatform_RightOnly() override;
    void ProcessFrame() override;

private:
    MOVESTATE moveState;
};

class XPlatform_Drop : public XPlatformBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, DROP = 2 };

    XPlatform_Drop(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XPlatform_Drop() override;
    void ProcessFrame() override;

private:
    MOVESTATE moveState;
    float verticalSpeed;
};

class XPlatform_Stay : public XPlatformBase {
public:
    XPlatform_Stay(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XPlatform_Stay() override;
    void ProcessFrame() override;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XShadowOnPlatform) == 20, "PDB XShadowOnPlatform");
static_assert(sizeof(XPlatformBase) == 68, "PDB XPlatformBase");
static_assert(sizeof(XPlatformList) == 156, "PDB XPlatformList");
static_assert(sizeof(XPlatform_Elevator) == 88, "PDB XPlatform_Elevator");
static_assert(sizeof(XPlatform_AutoX) == 72, "PDB XPlatform_AutoX");
static_assert(sizeof(XPlatform_AutoZ) == 72, "PDB XPlatform_AutoZ");
static_assert(sizeof(XPlatform_RightOnly) == 72, "PDB XPlatform_RightOnly");
static_assert(sizeof(XPlatform_Drop) == 76, "PDB XPlatform_Drop");
static_assert(sizeof(XPlatform_Stay) == 68, "PDB XPlatform_Stay");
#endif
