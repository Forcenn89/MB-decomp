#pragma once

#include "recovered_services.hpp"

struct JSplineData {
    D3DVECTOR pos;
    D3DVECTOR velocity;
    float distance;

    JSplineData();
};

class JSpline {
public:
    JSpline();
    virtual ~JSpline();

    void Init(int numNodes);
    void Deinit();
    int AddNode(const D3DVECTOR& node);
    int MergeEnds();
    D3DVECTOR GetPosition(const float& time) const;
    float GetTotalDistance() const;
    const D3DVECTOR& GetNodePos(int nodeIndex) const;

protected:
    void Reset();

private:
    int maxNodes;
    int nodeIndex;
    float maxDistance;
    JSplineData* list;
};

D3DVECTOR Spline_GetPosition(const D3DVECTOR& startPos,
                             const D3DVECTOR& startVel,
                             const D3DVECTOR& endPos,
                             const D3DVECTOR& endVel,
                             float time);
