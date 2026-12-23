#include "recovered_object3d.hpp"

#include <cfloat>
#include <cstring>

namespace {
constexpr DWORD kRenderLighting = 137;
constexpr DWORD kRenderTexturePerspective = 4;
constexpr DWORD kRenderAlphaBlend = 27;
constexpr DWORD kRenderSourceBlend = 19;
constexpr DWORD kRenderDestinationBlend = 20;
constexpr DWORD kRenderSpecular = 29;
constexpr DWORD kRenderZWrite = 14;

constexpr DWORD kStageColorOp = 1;
constexpr DWORD kStageColorArg1 = 2;
constexpr DWORD kStageColorArg2 = 3;
constexpr DWORD kStageAlphaOp = 4;
constexpr DWORD kStageAlphaArg1 = 5;
constexpr DWORD kStageAlphaArg2 = 6;
constexpr DWORD kStageMagFilter = 16;
constexpr DWORD kStageMinFilter = 17;
constexpr DWORD kStageMipFilter = 18;

constexpr DWORD kPrimitiveTriangleList = 4;
constexpr DWORD kVertexFormatLVertex = 0x1e2;
constexpr DWORD kDrawWait = 1;
constexpr DWORD kWorldTransform = 1;

void GetRenderState(IDirect3DDevice7* device, DWORD state, DWORD& value) {
    device->GetRenderState(static_cast<D3DRENDERSTATETYPE>(state), &value);
}

void SetRenderState(IDirect3DDevice7* device, DWORD state, DWORD value) {
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(state), value);
}

void GetTextureStageState(IDirect3DDevice7* device,
                          DWORD state,
                          DWORD& value) {
    device->GetTextureStageState(
        0, static_cast<D3DTEXTURESTAGESTATETYPE>(state), &value);
}

void SetTextureStageState(IDirect3DDevice7* device,
                          DWORD state,
                          DWORD value) {
    device->SetTextureStageState(
        0, static_cast<D3DTEXTURESTAGESTATETYPE>(state), value);
}

void SetPosition(D3DLVERTEX& vertex, const D3DVECTOR& position) {
    vertex.x = position.x;
    vertex.y = position.y;
    vertex.z = position.z;
}

void TransformVertex(D3DLVERTEX& target,
                    const D3DMATRIX& matrix,
                    D3DVERTEX& source,
                    D3DVERTEX& transformed) {
    SetVertexFromLVertex(source, target);
    D3DMath_VertexMatrixMultiply(transformed, source,
                                 const_cast<D3DMATRIX&>(matrix));
    SetLVertexFromVertex(target, transformed);
}
} // namespace

JObject3DList::JObject3DList() : list(new JBaseList()) {}

JObject3DList::~JObject3DList() {
    Empty();
    delete list;
    list = nullptr;
}

void JObject3DList::Append(JObject3DBase* item) {
    list->Append(item);
}

void JObject3DList::Empty() {
    for (DWORD index = 0; index < Count(); ++index) {
        delete GetAt(index);
    }
    list->Empty();
}

void JObject3DList::Remove(DWORD index) const {
    delete GetAt(index);
    list->Remove(index);
}

DWORD JObject3DList::Count() const {
    return list->Count();
}

JObject3DBase* JObject3DList::GetAt(DWORD index) const {
    return static_cast<JObject3DBase*>(list->GetData(index));
}

void JObject3DList::Render() {
    for (DWORD index = 0; index < Count(); ++index) {
        JObject3DBase* item = GetAt(index);
        if (item != nullptr) item->Render();
    }
}

JObject3DBase::JObject3DBase(CD3DApplication* application)
    : app(application), worldPos(MakeD3DVector(0.0f, 0.0f, 0.0f)), yaw(0.0f), pitch(0.0f),
      roll(0.0f), scale(MakeD3DVector(1.0f, 1.0f, 1.0f)), collisionRadius(0.0f),
      worldMatrix{} {
    D3DUtil_SetIdentityMatrix(worldMatrix);
}

JObject3DBase::~JObject3DBase() = default;

void JObject3DBase::SetWorldPos(const D3DVECTOR& position) {
    worldPos = position;
}

void JObject3DBase::SetWorldPos(JAXIS axis, float value) {
    if (axis == JAXIS_X) worldPos.x = value;
    else if (axis == JAXIS_Y) worldPos.y = value;
    else worldPos.z = value;
}

void JObject3DBase::ShiftWorldPos(const D3DVECTOR& delta) {
    worldPos = worldPos + delta;
}

void JObject3DBase::ShiftWorldPos(JAXIS axis, float amount) {
    if (axis == JAXIS_X) worldPos.x += amount;
    else if (axis == JAXIS_Y) worldPos.y += amount;
    else worldPos.z += amount;
}

void JObject3DBase::ShiftWorldPos_OnGround() {
    D3DVECTOR minimum;
    D3DVECTOR maximum;
    FindBoundaryBox(minimum, maximum);
    worldPos.y = -minimum.y;
}

const D3DVECTOR& JObject3DBase::GetWorldPos() const {
    return worldPos;
}

void JObject3DBase::SetYaw(float value) { yaw = value; }
void JObject3DBase::SetPitch(float value) { pitch = value; }
void JObject3DBase::SetRoll(float value) { roll = value; }
void JObject3DBase::SetScale(const D3DVECTOR& value) { scale = value; }
const float& JObject3DBase::GetYaw() const { return yaw; }
const float& JObject3DBase::GetPitch() const { return pitch; }
const float& JObject3DBase::GetRoll() const { return roll; }
const D3DVECTOR& JObject3DBase::GetScale() const { return scale; }

void JObject3DBase::SetCollisionRadius(float radius) {
    collisionRadius = radius;
}

int JObject3DBase::CheckCollisionRadius(JObject3DBase* other) {
    const float distance = ExactDistance(worldPos, other->worldPos);
    return collisionRadius + other->collisionRadius > distance;
}

void JObject3DBase::UpdateWorldMatrix() {
    D3DMATRIX transform{};
    D3DUtil_SetIdentityMatrix(worldMatrix);

    D3DUtil_SetScaleMatrix(transform, scale.x, scale.y, scale.z);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, transform);

    D3DUtil_SetRotateZMatrix(transform, roll);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, transform);
    D3DUtil_SetRotateXMatrix(transform, pitch);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, transform);
    D3DUtil_SetRotateYMatrix(transform, yaw);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, transform);
    D3DUtil_SetTranslateMatrix(transform, worldPos.x, worldPos.y, worldPos.z);
    D3DMath_MatrixMultiply(worldMatrix, worldMatrix, transform);
}

void JObject3DBase::_SetRenderState() {}
void JObject3DBase::_ResetRenderState() {}

void JObject3DBase::_SetWorldTransform() {
    app->GetD3DDevice()->SetTransform(
        static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform), &worldMatrix);
}

void JObject3DBase::_ResetWorldTransform() {
    D3DMATRIX identity{};
    D3DUtil_SetIdentityMatrix(identity);
    app->GetD3DDevice()->SetTransform(
        static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform), &identity);
}

JObject3D::JObject3D(CD3DApplication* application,
                     DWORD requestedVertexCount,
                     DWORD requestedIndexCount)
    : JObject3DBase(application), vertexCount(requestedVertexCount),
      vertexList(nullptr), indexCount(requestedIndexCount), indexList(nullptr),
      textureResId(0), stateLighting(0), statePerspective(0),
      stateAlphaBlend(0), stateSrcBlend(0), stateDestBlend(0),
      stateSpecular(0), stateZWriteEnable(0), stateColorOp(0),
      stateColorArg1(0), stateColorArg2(0), stateAlphaOp(0),
      stateAlphaArg1(0), stateAlphaArg2(0), stateMinFilter(0),
      stateMagFilter(0), stateMipFilter(0), usePerspective(0),
      alphaState(ALPHA_NONE), filterState(FILTER_NONE) {
    vertexList = new D3DLVERTEX[vertexCount];
    if (vertexList != nullptr) {
        std::memset(vertexList, 0, sizeof(D3DLVERTEX) * vertexCount);
    }
    indexList = new WORD[indexCount];
    if (indexList != nullptr) {
        std::memset(indexList, 0, sizeof(WORD) * indexCount);
    }
    SetColor(0xff, 0xff, 0xff, 0xff);
}

JObject3D::~JObject3D() {
    delete[] vertexList;
    vertexList = nullptr;
    delete[] indexList;
    indexList = nullptr;
}

void JObject3D::Shift(const D3DVECTOR& delta) {
    D3DMATRIX matrix{};
    D3DUtil_SetTranslateMatrix(matrix, const_cast<D3DVECTOR&>(delta));
    D3DVERTEX source{};
    D3DVERTEX transformed{};
    for (DWORD index = 0; index < vertexCount; ++index) {
        TransformVertex(vertexList[index], matrix, source, transformed);
    }
}

void JObject3D::Scale(const D3DVECTOR& value) {
    D3DMATRIX matrix{};
    D3DUtil_SetScaleMatrix(matrix, value.x, value.y, value.z);
    D3DVERTEX source{};
    D3DVERTEX transformed{};
    for (DWORD index = 0; index < vertexCount; ++index) {
        TransformVertex(vertexList[index], matrix, source, transformed);
    }
}

void JObject3D::Rotate(JAXIS axis, float angle) {
    D3DMATRIX matrix{};
    if (axis == JAXIS_X) D3DUtil_SetRotateXMatrix(matrix, angle);
    else if (axis == JAXIS_Y) D3DUtil_SetRotateYMatrix(matrix, angle);
    else D3DUtil_SetRotateZMatrix(matrix, angle);

    D3DVERTEX source{};
    D3DVERTEX transformed{};
    for (DWORD index = 0; index < vertexCount; ++index) {
        TransformVertex(vertexList[index], matrix, source, transformed);
    }
}

void JObject3D::FindBoundaryBox(D3DVECTOR& minimum, D3DVECTOR& maximum) {
    minimum = MakeD3DVector(FLT_MAX, FLT_MAX, FLT_MAX);
    // The original initializes the upper bound with FLT_MIN (smallest positive
    // normal), so this preserves its behavior for meshes entirely below zero.
    maximum = MakeD3DVector(FLT_MIN, FLT_MIN, FLT_MIN);
    for (DWORD index = 0; index < vertexCount; ++index) {
        const D3DLVERTEX& vertex = vertexList[index];
        if (minimum.x > vertex.x) minimum.x = vertex.x;
        if (minimum.y > vertex.y) minimum.y = vertex.y;
        if (minimum.z > vertex.z) minimum.z = vertex.z;
        if (vertex.x > maximum.x) maximum.x = vertex.x;
        if (vertex.y > maximum.y) maximum.y = vertex.y;
        if (vertex.z > maximum.z) maximum.z = vertex.z;
    }
}

void JObject3D::Render() {
    _SetWorldTransform();
    DrawMesh();
    _ResetWorldTransform();
}

void JObject3D::DrawMesh() {
    IDirect3DDevice7* device = app->GetD3DDevice();
    if (textureResId != 0) {
        device->SetTexture(0, D3DTextr_GetSurface(textureResId));
    }
    _SetRenderState();
    device->DrawIndexedPrimitive(
        static_cast<D3DPRIMITIVETYPE>(kPrimitiveTriangleList),
        kVertexFormatLVertex,
        vertexList,
        vertexCount,
        indexList,
        indexCount,
        kDrawWait);
    device->SetTexture(0, nullptr);
    _ResetRenderState();
}

void JObject3D::SetTexture(WORD resourceId) {
    textureResId = resourceId;
}

void JObject3D::SetColor(WORD red, WORD green, WORD blue, WORD alpha) {
    const DWORD color = (static_cast<DWORD>(alpha) << 24) |
                        (static_cast<DWORD>(red) << 16) |
                        (static_cast<DWORD>(green) << 8) |
                        static_cast<DWORD>(blue);
    for (DWORD index = 0; index < vertexCount; ++index) {
        vertexList[index].color = color;
    }
}

void JObject3D::SetAlpha(WORD alpha) {
    const DWORD alphaByte = static_cast<DWORD>(alpha) << 24;
    for (DWORD index = 0; index < vertexCount; ++index) {
        vertexList[index].color = (vertexList[index].color & 0x00ffffffu) |
                                  alphaByte;
    }
}

void JObject3D::SetAlphaFactor(float alphaFactor) {
    if (alphaFactor < 0.0f) alphaFactor = 0.0f;
    if (alphaFactor > 1.0f) alphaFactor = 1.0f;
    SetAlpha(static_cast<WORD>(alphaFactor * 255.0f));
}

DWORD JObject3D::GetVertexCount() const { return vertexCount; }
D3DLVERTEX JObject3D::GetVertexAt(DWORD vertexIndex) const {
    return vertexList[vertexIndex];
}
void JObject3D::SetVertexAt(DWORD vertexIndex, D3DLVERTEX vertex) {
    vertexList[vertexIndex] = vertex;
}
DWORD JObject3D::GetIndexCount() const { return indexCount; }
WORD JObject3D::GetIndexAt(DWORD indexIndex) const { return indexList[indexIndex]; }
void JObject3D::SetIndexAt(DWORD indexIndex, WORD value) {
    indexList[indexIndex] = value;
}
void JObject3D::UsePerspective(int enabled) { usePerspective = enabled; }
void JObject3D::SetAlphaState(ALPHA_STATE state) { alphaState = state; }
void JObject3D::SetFilterState(FILTER_STATE state) { filterState = state; }

void JObject3D::_SetRenderState() {
    IDirect3DDevice7* device = app->GetD3DDevice();
    GetRenderState(device, kRenderLighting, stateLighting);
    GetRenderState(device, kRenderTexturePerspective, statePerspective);

    if (alphaState != ALPHA_NONE) {
        GetRenderState(device, kRenderAlphaBlend, stateAlphaBlend);
        GetRenderState(device, kRenderSourceBlend, stateSrcBlend);
        GetRenderState(device, kRenderDestinationBlend, stateDestBlend);
        GetRenderState(device, kRenderSpecular, stateSpecular);
        GetRenderState(device, kRenderZWrite, stateZWriteEnable);
    }

    if (alphaState == ALPHA_PARTICLE || alphaState == ALPHA_TRANSPARENT) {
        GetTextureStageState(device, kStageColorOp, stateColorOp);
        GetTextureStageState(device, kStageColorArg1, stateColorArg1);
        GetTextureStageState(device, kStageColorArg2, stateColorArg2);
        GetTextureStageState(device, kStageAlphaOp, stateAlphaOp);
        GetTextureStageState(device, kStageAlphaArg1, stateAlphaArg1);
        GetTextureStageState(device, kStageAlphaArg2, stateAlphaArg2);
    }

    if (filterState != FILTER_NONE) {
        GetTextureStageState(device, kStageMinFilter, stateMinFilter);
        GetTextureStageState(device, kStageMagFilter, stateMagFilter);
        GetTextureStageState(device, kStageMipFilter, stateMipFilter);
    }

    SetRenderState(device, kRenderLighting, 0);
    SetRenderState(device, kRenderTexturePerspective,
                   static_cast<DWORD>(usePerspective));

    if (alphaState != ALPHA_NONE) {
        SetRenderState(device, kRenderAlphaBlend, 1);
        SetRenderState(device, kRenderSpecular, 0);
        SetRenderState(device, kRenderZWrite, 0);

        if (alphaState == ALPHA_PARTICLE) {
            SetRenderState(device, kRenderSourceBlend, 5);
            SetRenderState(device, kRenderDestinationBlend, 7);
            SetTextureStageState(device, kStageColorOp, 4);
            SetTextureStageState(device, kStageColorArg1, 2);
            SetTextureStageState(device, kStageColorArg2, 0);
            SetTextureStageState(device, kStageAlphaOp, 4);
            SetTextureStageState(device, kStageAlphaArg1, 2);
            SetTextureStageState(device, kStageAlphaArg2, 0);
        } else if (alphaState == ALPHA_SHADOW) {
            SetRenderState(device, kRenderSourceBlend, 1);
            SetRenderState(device, kRenderDestinationBlend, 3);
            SetTextureStageState(device, kStageColorOp, 4);
            SetTextureStageState(device, kStageColorArg1, 2);
            SetTextureStageState(device, kStageColorArg2, 0);
            SetTextureStageState(device, kStageAlphaOp, 4);
            SetTextureStageState(device, kStageAlphaArg1, 2);
            SetTextureStageState(device, kStageAlphaArg2, 0);
        } else if (alphaState == ALPHA_TRANSPARENT) {
            SetRenderState(device, kRenderSourceBlend, 5);
            SetRenderState(device, kRenderDestinationBlend, 6);
        }
    }

    if (filterState == FILTER_POINT) {
        SetTextureStageState(device, kStageMinFilter, 1);
        SetTextureStageState(device, kStageMagFilter, 1);
        SetTextureStageState(device, kStageMipFilter, 2);
    } else if (filterState == FILTER_LINEAR) {
        SetTextureStageState(device, kStageMinFilter, 2);
        SetTextureStageState(device, kStageMagFilter, 2);
        SetTextureStageState(device, kStageMipFilter, 3);
    }
}

void JObject3D::_ResetRenderState() {
    IDirect3DDevice7* device = app->GetD3DDevice();
    SetRenderState(device, kRenderLighting, stateLighting);
    SetRenderState(device, kRenderTexturePerspective, statePerspective);

    if (alphaState != ALPHA_NONE) {
        SetRenderState(device, kRenderAlphaBlend, stateAlphaBlend);
        SetRenderState(device, kRenderSourceBlend, stateSrcBlend);
        SetRenderState(device, kRenderDestinationBlend, stateDestBlend);
        SetRenderState(device, kRenderSpecular, stateSpecular);
        SetRenderState(device, kRenderZWrite, stateZWriteEnable);
    }

    if (alphaState == ALPHA_PARTICLE || alphaState == ALPHA_TRANSPARENT) {
        SetTextureStageState(device, kStageColorOp, stateColorOp);
        SetTextureStageState(device, kStageColorArg1, stateColorArg1);
        SetTextureStageState(device, kStageColorArg2, stateColorArg2);
        SetTextureStageState(device, kStageAlphaOp, stateAlphaOp);
        SetTextureStageState(device, kStageAlphaArg1, stateAlphaArg1);
        SetTextureStageState(device, kStageAlphaArg2, stateAlphaArg2);
    }

    if (filterState != FILTER_NONE) {
        SetTextureStageState(device, kStageMinFilter, stateMinFilter);
        SetTextureStageState(device, kStageMagFilter, stateMagFilter);
        SetTextureStageState(device, kStageMipFilter, stateMipFilter);
    }
}

JObject3D_Rect::JObject3D_Rect(CD3DApplication* application,
                               float sizeX,
                               float sizeZ)
    : JObject3D(application, 4, 6) {
    const float halfX = sizeX / 2.0f;
    const float halfZ = sizeZ / 2.0f;
    SetPosition(vertexList[0], MakeD3DVector(-halfX, 0.0f, halfZ));
    SetPosition(vertexList[1], MakeD3DVector(halfX, 0.0f, halfZ));
    SetPosition(vertexList[2], MakeD3DVector(-halfX, 0.0f, -halfZ));
    SetPosition(vertexList[3], MakeD3DVector(halfX, 0.0f, -halfZ));

    const WORD triangleIndices[6] = {0, 1, 3, 0, 3, 2};
    for (DWORD index = 0; index < indexCount; ++index) {
        indexList[index] = triangleIndices[index];
    }
    SetUV(0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
}

JObject3D_Rect::~JObject3D_Rect() = default;

void JObject3D_Rect::Render2(const D3DMATRIX& viewMatrix) {
    _SetWorldTransform2(viewMatrix);
    DrawMesh();
    _ResetWorldTransform();
}

void JObject3D_Rect::SetUV(float u0, float u1, float v0, float v1,
                           float offset) {
    const float left = u0 + offset;
    const float right = u1 - offset;
    const float top = v0 + offset;
    const float bottom = v1 - offset;
    vertexList[0].tu = left;
    vertexList[0].tv = top;
    vertexList[1].tu = right;
    vertexList[1].tv = top;
    vertexList[2].tu = left;
    vertexList[2].tv = bottom;
    vertexList[3].tu = right;
    vertexList[3].tv = bottom;
}

void JObject3D_Rect::_SetWorldTransform2(const D3DMATRIX& viewMatrix) {
    D3DMATRIX invertedView = viewMatrix;
    D3DMATRIX worldFromView;
    D3DMath_MatrixInvert(worldFromView, invertedView);
    float* matrixValues = reinterpret_cast<float*>(&worldFromView);
    matrixValues[12] = worldPos.x;
    matrixValues[13] = worldPos.y;
    matrixValues[14] = worldPos.z;
    app->GetD3DDevice()->SetTransform(
        static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform), &worldFromView);
}

JObject3D_Shadow::JObject3D_Shadow(CD3DApplication* application,
                                   float sizeX,
                                   float sizeZ)
    : JObject3D_Rect(application, sizeX, sizeZ) {
    UsePerspective(1);
    SetAlphaState(ALPHA_SHADOW);
    SetFilterState(FILTER_LINEAR);
}

JObject3D_Shadow::~JObject3D_Shadow() = default;

JObject3D_Particle::JObject3D_Particle(CD3DApplication* application,
                                       float sizeX,
                                       float sizeZ)
    : JObject3D_Rect(application, sizeX, sizeZ) {
    Rotate(JAXIS_X, -1.57079637f);
    UsePerspective(0);
    SetAlphaState(ALPHA_PARTICLE);
    SetFilterState(FILTER_LINEAR);
}

JObject3D_Particle::~JObject3D_Particle() = default;

void SetLVertexFromVector(D3DLVERTEX& lvertex, const D3DVECTOR& vector) {
    lvertex.x = vector.x;
    lvertex.y = vector.y;
    lvertex.z = vector.z;
}

void SetLVertexFromVertex(D3DLVERTEX& lvertex, const D3DVERTEX& vertex) {
    lvertex.x = vertex.x;
    lvertex.y = vertex.y;
    lvertex.z = vertex.z;
}

void SetVertexFromLVertex(D3DVERTEX& vertex, const D3DLVERTEX& lvertex) {
    vertex.x = lvertex.x;
    vertex.y = lvertex.y;
    vertex.z = lvertex.z;
}

void D3DUtil_SetTranslateMatrix(D3DMATRIX& matrix, D3DVECTOR& vector) {
    D3DUtil_SetTranslateMatrix(matrix, vector.x, vector.y, vector.z);
}

