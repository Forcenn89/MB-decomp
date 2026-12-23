#include "recovered_spline.hpp"

#include <cstdint>
#include <cstring>
#include <new>

namespace {
D3DMATRIX MakePositionMixer() {
    D3DMATRIX matrix;
    // Original initializer 0x4023f0: cubic Hermite coefficients for rows
    // [start tangent, start position, end position, end tangent].
    const float values[16] = {
         1.0f, 2.0f, -2.0f, 1.0f,
        -2.0f, -3.0f, 3.0f, -1.0f,
         1.0f, 0.0f, 0.0f, 0.0f,
         0.0f, 1.0f, 0.0f, 0.0f
    };
    std::memcpy(&matrix, values, sizeof(values));
    return matrix;
}
D3DMATRIX POSITION_MIXER = MakePositionMixer();
}

JSplineData::JSplineData() {}

JSpline::JSpline()
    : maxNodes(0), nodeIndex(0), maxDistance(0.0f), list(nullptr) {}

JSpline::~JSpline() {}

void JSpline::Init(int numNodes) {
    const std::uint32_t countBits = static_cast<std::uint32_t>(numNodes);
    const std::uint64_t requestedBytes =
        static_cast<std::uint64_t>(countBits) * sizeof(JSplineData);
    const unsigned int allocationBytes =
        requestedBytes > 0xffffffffu
            ? 0xffffffffu
            : static_cast<unsigned int>(requestedBytes);
    JSplineData* allocated = static_cast<JSplineData*>(
        ::operator new[](allocationBytes));
    if (allocated != nullptr) {
        for (std::uint32_t i = 0; i < countBits; ++i) {
            ::new (static_cast<void*>(allocated + i)) JSplineData();
        }
    }
    list = allocated;
    maxNodes = numNodes;
    Reset();
}

void JSpline::Deinit() {
    if (list != nullptr) {
        ::operator delete[](list);
    }
    list = nullptr;
    maxNodes = 0;
}

int JSpline::AddNode(const D3DVECTOR& node) {
    if (nodeIndex >= maxNodes) {
        return 0;
    }

    list[nodeIndex].pos = node;
    if (nodeIndex == 0) {
        list[nodeIndex].velocity = MakeD3DVector(0.0f, 0.0f, 0.0f);
        list[nodeIndex].distance = 1.0f;
        maxDistance = 0.0f;
        ++nodeIndex;
        return 1;
    }

    const D3DVECTOR displacement = node - list[nodeIndex - 1].pos;
    list[nodeIndex].velocity = Normalize(displacement);
    list[nodeIndex - 1].distance = Magnitude(displacement);
    maxDistance += list[nodeIndex - 1].distance;

    if (nodeIndex == 1) {
        list[0].velocity = list[1].velocity;
        ++nodeIndex;
        return 1;
    }

    D3DVECTOR previousSegment =
        list[nodeIndex - 1].pos - list[nodeIndex - 2].pos;
    if (list[nodeIndex - 2].distance > 0.0f) {
        previousSegment = previousSegment *
            (1.0f / list[nodeIndex - 2].distance);
    }

    list[nodeIndex - 1].velocity =
        list[nodeIndex].velocity + previousSegment;
    list[nodeIndex - 1].velocity = list[nodeIndex - 1].velocity * 0.5f;
    list[nodeIndex - 1].velocity = Normalize(list[nodeIndex - 1].velocity);

    list[nodeIndex].velocity = list[nodeIndex].velocity * 3.0f;
    list[nodeIndex].velocity =
        list[nodeIndex].velocity - list[nodeIndex - 1].velocity;
    list[nodeIndex].velocity = Normalize(list[nodeIndex].velocity);

    if (nodeIndex == 2) {
        list[0].velocity = list[0].velocity * 3.0f - list[1].velocity;
        list[0].velocity = Normalize(list[0].velocity);
    }

    ++nodeIndex;
    return 1;
}

int JSpline::MergeEnds() {
    if (nodeIndex < 3) {
        return 0;
    }

    list[nodeIndex - 1].pos = list[0].pos;

    D3DVECTOR firstDirection = list[1].pos - list[0].pos;
    firstDirection = firstDirection * (1.0f / list[0].distance);

    D3DVECTOR lastDirection =
        list[nodeIndex - 1].pos - list[nodeIndex - 2].pos;
    lastDirection = lastDirection *
        (1.0f / list[nodeIndex - 2].distance);

    D3DVECTOR seamDirection = firstDirection + lastDirection;
    seamDirection = seamDirection * 0.5f;
    seamDirection = Normalize(seamDirection);
    list[0].velocity = seamDirection;
    list[nodeIndex - 1].velocity = seamDirection;
    return 1;
}

D3DVECTOR JSpline::GetPosition(const float& time) const {
    const float targetDistance = time * maxDistance;
    float traversedDistance = 0.0f;
    int segmentIndex = 0;

    while (segmentIndex < nodeIndex - 1 &&
           targetDistance > traversedDistance + list[segmentIndex].distance) {
        traversedDistance += list[segmentIndex].distance;
        ++segmentIndex;
    }

    float segmentTime = targetDistance - traversedDistance;
    if (list[segmentIndex].distance > 0.0f) {
        segmentTime /= list[segmentIndex].distance;
    }

    if (segmentIndex == nodeIndex - 1) {
        return list[segmentIndex].pos;
    }

    // Tangents are stored as directions; the original scales both by the
    // current chord length before evaluating its Hermite polynomial.
    const float segmentDistance = list[segmentIndex].distance;
    return Spline_GetPosition(list[segmentIndex].pos,
                              list[segmentIndex].velocity * segmentDistance,
                              list[segmentIndex + 1].pos,
                              list[segmentIndex + 1].velocity * segmentDistance,
                              segmentTime);
}

float JSpline::GetTotalDistance() const {
    return maxDistance;
}

const D3DVECTOR& JSpline::GetNodePos(int index) const {
    return list[index].pos;
}

void JSpline::Reset() {
    const std::uint32_t resetBytes =
        static_cast<std::uint32_t>(maxNodes) *
        static_cast<std::uint32_t>(sizeof(JSplineData));
    std::memset(list, 0, resetBytes);
    nodeIndex = 0;
    maxDistance = 0.0f;
}

D3DVECTOR Spline_GetPosition(const D3DVECTOR& startPos,
                             const D3DVECTOR& startVel,
                             const D3DVECTOR& endPos,
                             const D3DVECTOR& endVel,
                             float time) {
    D3DMATRIX points;
    D3DUtil_SetIdentityMatrix(points);
    float* pointValues = reinterpret_cast<float*>(&points);
    pointValues[0] = startVel.x;
    pointValues[1] = startVel.y;
    pointValues[2] = startVel.z;
    pointValues[4] = startPos.x;
    pointValues[5] = startPos.y;
    pointValues[6] = startPos.z;
    pointValues[8] = endPos.x;
    pointValues[9] = endPos.y;
    pointValues[10] = endPos.z;
    pointValues[12] = endVel.x;
    pointValues[13] = endVel.y;
    pointValues[14] = endVel.z;

    D3DMATRIX coefficients;
    D3DMath_MatrixMultiply(coefficients, POSITION_MIXER, points);
    float* coefficientValues = reinterpret_cast<float*>(&coefficients);
    coefficientValues[3] = 0.0f;
    coefficientValues[7] = 0.0f;
    coefficientValues[11] = 0.0f;
    coefficientValues[15] = 1.0f;

    const float timeSquared = time * time;
    const float timeCubed = time * time * time;
    D3DVECTOR polynomial = MakeD3DVector(timeCubed, timeSquared, time);
    D3DVECTOR position;
    D3DMath_VectorMatrixMultiply(position, polynomial, coefficients);
    return position;
}
