#pragma once

#include "recovered_application.hpp"

class JObject3DX;

class XCollideBox {
public:
    XCollideBox(XApplication* app, float width, float height);
    XCollideBox(XApplication* app, const D3DVECTOR& size);
    virtual ~XCollideBox();

    const float& WidthX() const;
    const float& WidthZ() const;
    const float& WidthHalfX() const;
    const float& WidthHalfZ() const;
    const float& Height() const;
    const D3DVECTOR& Pos() const;
    const D3DVECTOR& Node1() const;
    const D3DVECTOR& Node2() const;

    void SetPos(const D3DVECTOR& pos);
    void SetPosX(const float& x);
    void SetPosZ(const float& z);
    void SetPosY(const float& y);

    int CollisionCheck(const D3DVECTOR& pos) const;
    int CollisionCheck(const XCollideBox& box) const;
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox,
                        int ignoreY) const;
    int CollisionCheckY(float& desiredY, const XCollideBox& otherBox) const;
    void Render();

private:
    XApplication* app;
    D3DVECTOR pos;
    JObject3DX* model;
    float widthX;
    float widthZ;
    float widthHalfX;
    float widthHalfZ;
    float height;
    D3DVECTOR node1;
    D3DVECTOR node2;
};

class XCollideSphere {
public:
    XCollideSphere(XApplication* app, float radius);
    virtual ~XCollideSphere();

    void SetPos(const D3DVECTOR& pos);
    void SetRadius(float radius) { this->radius = radius; }
    void Render();

private:
    XApplication* app;
    D3DVECTOR pos;
    float radius;
    JObject3DX* model;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XCollideBox) == 68, "PDB XCollideBox");
static_assert(sizeof(XCollideSphere) == 28, "PDB XCollideSphere");
#endif
