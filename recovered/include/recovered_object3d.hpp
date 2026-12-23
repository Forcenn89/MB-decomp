#pragma once

#include "recovered_services.hpp"

enum JAXIS : int { JAXIS_X = 0, JAXIS_Y = 1, JAXIS_Z = 2 };

class JObject3DBase {
public:
    explicit JObject3DBase(CD3DApplication* application);
    virtual ~JObject3DBase();

    void SetWorldPos(const D3DVECTOR& position);
    void SetWorldPos(JAXIS axis, float value);
    void ShiftWorldPos(const D3DVECTOR& delta);
    void ShiftWorldPos(JAXIS axis, float amount);
    void ShiftWorldPos_OnGround();
    const D3DVECTOR& GetWorldPos() const;
    void SetYaw(float value);
    void SetPitch(float value);
    void SetRoll(float value);
    void SetScale(const D3DVECTOR& value);
    const float& GetYaw() const;
    const float& GetPitch() const;
    const float& GetRoll() const;
    const D3DVECTOR& GetScale() const;
    void SetCollisionRadius(float radius);
    int CheckCollisionRadius(JObject3DBase* other);

    virtual void Shift(const D3DVECTOR& delta) = 0;
    virtual void Scale(const D3DVECTOR& value) = 0;
    virtual void Rotate(JAXIS axis, float angle) = 0;
    virtual void FindBoundaryBox(D3DVECTOR& minimum, D3DVECTOR& maximum) = 0;
    virtual void Render() = 0;
    virtual void UpdateWorldMatrix();

protected:
    virtual void _SetRenderState();
    virtual void _ResetRenderState();
    void _SetWorldTransform();
    void _ResetWorldTransform();

    CD3DApplication* app;
    D3DVECTOR worldPos;
    float yaw;
    float pitch;
    float roll;
    D3DVECTOR scale;
    float collisionRadius;
    D3DMATRIX worldMatrix;
};

class JObject3D : public JObject3DBase {
public:
    enum ALPHA_STATE { ALPHA_NONE = 0, ALPHA_PARTICLE = 1,
                       ALPHA_SHADOW = 2, ALPHA_TRANSPARENT = 3 };
    enum FILTER_STATE { FILTER_NONE = 0, FILTER_POINT = 1, FILTER_LINEAR = 2 };

    JObject3D(CD3DApplication* application, DWORD vertexCount, DWORD indexCount);
    ~JObject3D() override;
    void Shift(const D3DVECTOR& delta) override;
    void Scale(const D3DVECTOR& value) override;
    void Rotate(JAXIS axis, float angle) override;
    void FindBoundaryBox(D3DVECTOR& minimum, D3DVECTOR& maximum) override;
    void Render() override;

    void SetTexture(WORD resourceId);
    void SetColor(WORD red, WORD green, WORD blue, WORD alpha);
    void SetAlpha(WORD alpha);
    void SetAlphaFactor(float alphaFactor);
    DWORD GetVertexCount() const;
    D3DLVERTEX GetVertexAt(DWORD vertexIndex) const;
    void SetVertexAt(DWORD vertexIndex, D3DLVERTEX vertex);
    DWORD GetIndexCount() const;
    WORD GetIndexAt(DWORD indexIndex) const;
    void SetIndexAt(DWORD indexIndex, WORD value);
    void UsePerspective(int enabled);
    void SetAlphaState(ALPHA_STATE state);
    void SetFilterState(FILTER_STATE state);

protected:
    void DrawMesh();
    void _SetRenderState() override;
    void _ResetRenderState() override;

    DWORD vertexCount;
    D3DLVERTEX* vertexList;
    DWORD indexCount;
    WORD* indexList;
    WORD textureResId;

private:
    DWORD stateLighting;
    DWORD statePerspective;
    DWORD stateAlphaBlend;
    DWORD stateSrcBlend;
    DWORD stateDestBlend;
    DWORD stateSpecular;
    DWORD stateZWriteEnable;
    DWORD stateColorOp;
    DWORD stateColorArg1;
    DWORD stateColorArg2;
    DWORD stateAlphaOp;
    DWORD stateAlphaArg1;
    DWORD stateAlphaArg2;
    DWORD stateMinFilter;
    DWORD stateMagFilter;
    DWORD stateMipFilter;
    int usePerspective;
    ALPHA_STATE alphaState;
    FILTER_STATE filterState;
};

class JObject3D_Rect : public JObject3D {
public:
    JObject3D_Rect(CD3DApplication* application, float sizeX, float sizeZ);
    ~JObject3D_Rect() override;
    virtual void Render2(const D3DMATRIX& viewMatrix);
    void SetUV(float u0, float u1, float v0, float v1, float offset);
    void _SetWorldTransform2(const D3DMATRIX& viewMatrix);
};

class JObject3D_Shadow : public JObject3D_Rect {
public:
    JObject3D_Shadow(CD3DApplication* application, float sizeX, float sizeZ);
    ~JObject3D_Shadow() override;
};

class JObject3D_Particle : public JObject3D_Rect {
public:
    JObject3D_Particle(CD3DApplication* application, float sizeX, float sizeZ);
    ~JObject3D_Particle() override;
};

class JObject3DList {
public:
    JObject3DList();
    virtual ~JObject3DList();
    void Append(JObject3DBase* item);
    void Empty();
    void Remove(DWORD index) const;
    DWORD Count() const;
    JObject3DBase* GetAt(DWORD index) const;
    void Render();

private:
    JBaseList* list;
};

void SetLVertexFromVector(D3DLVERTEX& lvertex, const D3DVECTOR& vector);
void SetLVertexFromVertex(D3DLVERTEX& lvertex, const D3DVERTEX& vertex);
void SetVertexFromLVertex(D3DVERTEX& vertex, const D3DLVERTEX& lvertex);
void D3DUtil_SetTranslateMatrix(D3DMATRIX& matrix, D3DVECTOR& vector);

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JObject3DList) == 8, "PDB JObject3DList");
static_assert(sizeof(JObject3DBase) == 112, "PDB JObject3DBase");
static_assert(sizeof(JObject3D) == 208, "PDB JObject3D");
static_assert(sizeof(JObject3D_Rect) == 208, "PDB JObject3D_Rect");
static_assert(sizeof(JObject3D_Shadow) == 208, "PDB JObject3D_Shadow");
static_assert(sizeof(JObject3D_Particle) == 208, "PDB JObject3D_Particle");
#endif
