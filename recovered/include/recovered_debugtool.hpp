#pragma once

#include "recovered_services.hpp"

class JDebugSphere {
public:
    explicit JDebugSphere(JModelList* modelList);
    virtual ~JDebugSphere();
    void SetVisible(int visible);
    int IsVisible() const;
    void SetPos(const D3DVECTOR& position);
    void SetRadius(float radius);
    void Render();

private:
    JModelList* modelList;
    JObject3DX* model;
    int visible;
};

class JDebugDrawManager {
public:
    explicit JDebugDrawManager(JModelList* modelList);
    virtual ~JDebugDrawManager();
    void ShowSphere(const D3DVECTOR& position,float radius);
    void Render();

private:
    JDebugSphere* sphereArray[10];
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JDebugDrawManager)==44,"PDB JDebugDrawManager");
static_assert(sizeof(JDebugSphere)==16,"PDB JDebugSphere");
#endif
