#pragma once

#include "recovered_application.hpp"

// Layout and member contracts from the matching MageBros.pdb (XCamera, 128 B).
class XCamera {
public:
    enum STATE : int { NON = 0, WAIT = 1 };

    XCamera(const XCamera&);
    explicit XCamera(XApplication*);
    virtual ~XCamera();
    void ResetForGame(XGameObject* game);
    void ResetForTitle();
    void ResetForEnding();
    void DoSetTransform();
    STATE GetState() const;
    const D3DMATRIX& GetViewMatrix() const;
    const D3DVECTOR& GetLookAtPos() const;
    void IncrVerticalAngle(unsigned long frameCount);
    void DecrVerticalAngle(unsigned long frameCount);
    BYTE IsVisible(const D3DVECTOR& pos) const;
    BYTE IsUpdatable(const D3DVECTOR& pos) const;
    void StartShaking(float shakeMagnitude);
    void ProcessFrame(XGameObject* game);
    XCamera& operator=(const XCamera&);

protected:
    void _UpdateLookAtPos(float targetZ);
    void _UpdateShake();
    void _UpdateViewMatrix();

private:
    XApplication* app;
    STATE state;
    unsigned int localTime;
    D3DVECTOR lookAtPos;
    D3DVECTOR refPos;
    float distance;
    float verticalAngle;
    float horizontalAngle;
    float minLookAtZ;
    float maxLookAtZ;
    float shakeMagnitude;
    D3DMATRIX viewMatrix;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(XCamera) == 128, "PDB XCamera");
#endif
