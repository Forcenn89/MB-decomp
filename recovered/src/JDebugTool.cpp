#include "recovered_debugtool.hpp"

#include <new>

namespace {
constexpr int kSphereCount=10;
constexpr WORD kSphereModelResource=0x0189;
constexpr float kSphereModelDiameter=2.0f;
int currentSphereIndex=0; // original module static at VA 0x004d6c08
}

// Original 0x0041a4b0.
JDebugDrawManager::JDebugDrawManager(JModelList* modelList) {
    currentSphereIndex=0;
    for(;currentSphereIndex<kSphereCount;++currentSphereIndex)
        sphereArray[currentSphereIndex]=new(std::nothrow) JDebugSphere(modelList);
}

// Original 0x0041a570.
JDebugDrawManager::~JDebugDrawManager() {
    currentSphereIndex=0;
    for(;currentSphereIndex<kSphereCount;++currentSphereIndex) {
        delete sphereArray[currentSphereIndex];
        sphereArray[currentSphereIndex]=nullptr;
    }
}

// Original 0x0041a600. Reuse the first sphere not currently queued for render.
void JDebugDrawManager::ShowSphere(const D3DVECTOR& position,float radius) {
    currentSphereIndex=0;
    for(;currentSphereIndex<kSphereCount;++currentSphereIndex) {
        JDebugSphere* sphere=sphereArray[currentSphereIndex];
        if(sphere && !sphere->IsVisible()) {
            sphere->SetPos(position);
            sphere->SetRadius(radius);
            sphere->SetVisible(1);
            break;
        }
    }
}

// Original 0x0041a690. Each queued debug sphere is visible for one render pass.
void JDebugDrawManager::Render() {
    currentSphereIndex=0;
    for(;currentSphereIndex<kSphereCount;++currentSphereIndex) {
        JDebugSphere* sphere=sphereArray[currentSphereIndex];
        if(sphere) {
            sphere->Render();
            sphere->SetVisible(0);
        }
    }
}

// Original 0x0041a6f0. Resource 0x189 is the debug sphere mesh.
JDebugSphere::JDebugSphere(JModelList* _modelList)
    : modelList(_modelList),model(nullptr),visible(0) {
    model=new(std::nothrow) JObject3DX(modelList,kSphereModelResource);
}

// Original 0x0041a7b0.
JDebugSphere::~JDebugSphere() {
    delete model;
    model=nullptr;
}

// Original 0x0041a810.
void JDebugSphere::SetVisible(int _visible) { visible=_visible; }

// Original 0x0041a830.
int JDebugSphere::IsVisible() const { return visible; }

// Original 0x0041a850.
void JDebugSphere::SetPos(const D3DVECTOR& position) {
    if(model)model->SetPos(position);
}

// Original 0x0041a870. The model's initial scale is normalized to diameter 2.
void JDebugSphere::SetRadius(float radius) {
    if(!model || !modelList)return;
    const D3DVECTOR& initialScale=modelList->GetInitScale();
    const float diameter=radius*kSphereModelDiameter;
    const D3DVECTOR scale = MakeD3DVector(diameter/initialScale.x,
                          diameter/initialScale.y,
                          diameter/initialScale.z);
    model->SetScale(scale);
}

// Original 0x0041a920.
void JDebugSphere::Render() {
    if(visible && model) {
        model->UpdateWorldMatrix();
        model->Render();
    }
}
