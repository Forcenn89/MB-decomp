#include "recovered_services.hpp"

JModelList::JModelList(CD3DApplication* application)
    : app(application), list(new JBaseList()),
      initScale(MakeD3DVector(1.0f, 1.0f, 1.0f)), initRotate(MakeD3DVector(0.0f, 0.0f, 0.0f)) {}

JModelList::~JModelList() {
    Empty();
    delete list;
    list = nullptr;
}

const D3DVECTOR& JModelList::GetInitScale() const { return initScale; }
const D3DVECTOR& JModelList::GetInitRotate() const { return initRotate; }

void JModelList::SetInitScale(const D3DVECTOR& value) { initScale = value; }
void JModelList::SetInitRotate(const D3DVECTOR& value) { initRotate = value; }

JModel* JModelList::CreateModel(WORD resourceId) {
    JModel* model = GetModel(resourceId);
    if (model != nullptr) return model;

    model = new JModel(resourceId);
    model->GetMesh()->Rotate(initRotate);
    model->GetMesh()->Scale(initScale);
    list->Append(model);
    return model;
}

JModel* JModelList::GetModel(WORD resourceId) const {
    for (ListItem* item = list->GetFirstItem(); item != nullptr;
         item = item->next) {
        auto* model = static_cast<JModel*>(item->data);
        if (model->GetResId() == resourceId) return model;
    }
    return nullptr;
}

DWORD JModelList::Count() const { return list->Count(); }

void JModelList::Remove(WORD resourceId) {
    for (DWORD index = 0; index < list->Count(); ++index) {
        auto* model = static_cast<JModel*>(list->GetData(index));
        if (model->GetResId() != resourceId) continue;
        delete model;
        list->Remove(index);
        break;
    }
}

void JModelList::Empty() {
    for (ListItem* item = list->GetFirstItem(); item != nullptr;
         item = item->next) {
        auto* model = static_cast<JModel*>(item->data);
        delete model;
        item->data = nullptr;
    }
    list->Empty();
}

JModel::JModel(WORD resourceId)
    : resId(resourceId), mesh(new CD3DFile()) {
    mesh->LoadFromResource(resId);
}

JModel::~JModel() {
    delete mesh;
    mesh = nullptr;
}

const WORD& JModel::GetResId() const { return resId; }
CD3DFile* JModel::GetMesh() const { return mesh; }

JObject3DX::JObject3DX(JModelList* models, WORD resourceId)
    : modelList(models), pos(MakeD3DVector(0.0f, 0.0f, 0.0f)),
      scale(MakeD3DVector(1.0f, 1.0f, 1.0f)), roll(0.0f), yaw(0.0f), pitch(0.0f),
      currentFrame(0), useWhiteMaterial(0), useFlatShade(0),
      stateShadeMode(0), pColModel(nullptr), collisionModel(nullptr) {
    D3DUtil_SetIdentityMatrix(shiftMatrix);
    D3DUtil_SetIdentityMatrix(scaleMatrix);
    D3DUtil_SetIdentityMatrix(rollMatrix);
    D3DUtil_SetIdentityMatrix(pitchMatrix);
    D3DUtil_SetIdentityMatrix(yawMatrix);
    D3DUtil_SetIdentityMatrix(worldMatrix);
    D3DUtil_SetIdentityMatrix(identMatrix);
    for (JModel*& model : pModelArray) model = nullptr;
    pModelArray[0] = modelList->CreateModel(resourceId);
}

JObject3DX::~JObject3DX() {
    delete collisionModel;
    collisionModel = nullptr;
}

const D3DVECTOR& JObject3DX::GetPos() const { return pos; }
const D3DVECTOR& JObject3DX::GetScale() const { return scale; }
const float& JObject3DX::GetRoll() const { return roll; }
const float& JObject3DX::GetPitch() const { return pitch; }
const float& JObject3DX::GetYaw() const { return yaw; }

void JObject3DX::SetPos(const D3DVECTOR& value) {
    pos = value;
    D3DUtil_SetTranslateMatrix(shiftMatrix, pos.x, pos.y, pos.z);
}

void JObject3DX::SetScale(const D3DVECTOR& value) {
    scale = value;
    D3DUtil_SetScaleMatrix(scaleMatrix, scale.x, scale.y, scale.z);
}

void JObject3DX::SetRoll(float value) {
    roll = value;
    D3DUtil_SetRotateZMatrix(rollMatrix, roll);
}

void JObject3DX::SetPitch(float value) {
    pitch = value;
    D3DUtil_SetRotateXMatrix(pitchMatrix, pitch);
}

void JObject3DX::SetYaw(float value) {
    yaw = value;
    D3DUtil_SetRotateYMatrix(yawMatrix, yaw);
}

void JObject3DX::AppendFrame(WORD resourceId) {
    int frameIndex = 0;
    for (; frameIndex < 16; ++frameIndex) {
        if (pModelArray[frameIndex] == nullptr) break;
    }

    JModel* model = modelList->CreateModel(resourceId);
    if (frameIndex < 16) {
        pModelArray[frameIndex] = model;
    } else {
        // The original store at object offset 0x23c aliases pColModel when
        // all sixteen frame slots are full.
        pColModel = model;
    }
}

void JObject3DX::SetCurrentFrame(int frame) { currentFrame = frame; }

void JObject3DX::SetCollisionModel(WORD resourceId) {
    pColModel = modelList->CreateModel(resourceId);
    CD3DFileObject* object = pColModel->GetMesh()->FindObject(nullptr)->GetChild();
    collisionModel = newCollisionModel3D(false);

    for (DWORD index = 0; index < object->m_dwNumIndices; index += 3) {
        const D3DVERTEX& first = object->m_pVertices[object->m_pIndices[index]];
        const D3DVERTEX& second = object->m_pVertices[object->m_pIndices[index + 1]];
        const D3DVERTEX& third = object->m_pVertices[object->m_pIndices[index + 2]];
        collisionModel->addTriangle(
            first.x, first.y, first.z,
            second.x, second.y, second.z,
            third.x, third.y, third.z);
    }
    collisionModel->finalize();
}

int JObject3DX::CheckCollision(const JObject3DX& other) const {
    return collisionModel->collision(other.collisionModel, -1, 0, nullptr);
}

int JObject3DX::CheckCollision_Sphere(const D3DVECTOR& center,
                                     const float& radius) const {
    return collisionModel->sphereCollision(
        const_cast<float*>(&center.x), radius);
}

void JObject3DX::FindBoundaryBox(D3DVECTOR& minimum, D3DVECTOR& maximum) {
    CD3DFile* mesh = pModelArray[0]->GetMesh();
    mesh->GetBoxMin(minimum);
    mesh->GetBoxMax(maximum);
}

void JObject3DX::UseFlatShade(int enabled) { useFlatShade = enabled; }
void JObject3DX::UseWhiteMaterial(int enabled) { useWhiteMaterial = enabled; }

void JObject3DX::UpdateWorldMatrix() {
    D3DUtil_SetIdentityMatrix(worldMatrix);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, scaleMatrix);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, rollMatrix);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, pitchMatrix);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, yawMatrix);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, shiftMatrix);
    if (collisionModel != nullptr) {
        collisionModel->setTransform(reinterpret_cast<float*>(&worldMatrix));
    }
}

void JObject3DX::Render() {
    JModel* model = pModelArray[currentFrame];
    if (model == nullptr) return;

    IDirect3DDevice7* device = modelList->app->GetD3DDevice();
    device->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(1), &worldMatrix);
    _SetRenderState();
    model->GetMesh()->Render(device);
    _ResetRenderState();
    device->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(1), &identMatrix);
}

void JObject3DX::_SetRenderState() {
    CD3DFile* mesh = pModelArray[currentFrame]->GetMesh();
    mesh->UseWhiteMaterial(useWhiteMaterial);
    IDirect3DDevice7* device = modelList->app->GetD3DDevice();
    device->GetRenderState(static_cast<D3DRENDERSTATETYPE>(9),
                           &stateShadeMode);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(9), 2);
}

void JObject3DX::_ResetRenderState() {
    IDirect3DDevice7* device = modelList->app->GetD3DDevice();
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(9),
                           stateShadeMode);
}

void D3DUtil_SetScaleMatrix(D3DMATRIX& matrix,
                            float scaleX, float scaleY, float scaleZ) {
    D3DUtil_SetIdentityMatrix(matrix);
    float* values = reinterpret_cast<float*>(&matrix);
    values[0] = scaleX;
    values[5] = scaleY;
    values[10] = scaleZ;
}

void D3DUtil_SetTranslateMatrix(D3DMATRIX& matrix,
                                float translateX, float translateY,
                                float translateZ) {
    D3DUtil_SetIdentityMatrix(matrix);
    float* values = reinterpret_cast<float*>(&matrix);
    values[12] = translateX;
    values[13] = translateY;
    values[14] = translateZ;
}

CD3DFileObject* CD3DFileObject::GetChild() { return m_pChild; }
