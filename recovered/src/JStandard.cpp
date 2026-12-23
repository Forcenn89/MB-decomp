#include "recovered_standard.hpp"

#include <cmath>
#include <cstdlib>

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = 1.57079632679489661923f;
constexpr float kTwoPi = 6.28318530717958647692f;

// The three original float wrappers widened their arguments to double,
// called the CRT's double routines, then narrowed the result back to float.
float Atan2F(float y, float x) {
    return static_cast<float>(std::atan2(static_cast<double>(y),
                                         static_cast<double>(x)));
}

float AtanF(float value) {
    return static_cast<float>(std::atan(static_cast<double>(value)));
}

float FabsF(float value) {
    return static_cast<float>(std::fabs(static_cast<double>(value)));
}

float SqrtF(float value) {
    return static_cast<float>(std::sqrt(static_cast<double>(value)));
}

float ApproxDistanceFromComponents(float dx, float dy, float dz) {
    dx = FabsF(dx);
    dy = FabsF(dy);
    dz = FabsF(dz);
    float estimate = dx + dy;
    estimate = estimate + dz;
    if (estimate > 0.0f) {
        float squared = dx * dx;
        squared = squared + dy * dy;
        squared = squared + dz * dz;
        estimate = (squared / estimate + estimate) * 0.5f;
        estimate = (squared / estimate + estimate) * 0.5f;
    }
    return estimate;
}

float ApproxDistanceFromXZ(float dx, float dz) {
    dx = FabsF(dx);
    dz = FabsF(dz);
    float estimate = dx + dz;
    if (estimate > 0.0f) {
        const float squared = dx * dx + dz * dz;
        estimate = (squared / estimate + estimate) * 0.5f;
        estimate = (squared / estimate + estimate) * 0.5f;
    }
    return estimate;
}

} // namespace

void Randomize() {
    std::srand(static_cast<unsigned int>(GetTickCount()));
}

long Random(long value) {
    if (value <= 0) return 0;
    return static_cast<long>(std::rand() % value);
}

float UnitRand() {
    return static_cast<float>(std::rand() % 1000) / 1000.0f;
}

float RandomF(float min, float max) {
    return UnitRand() * (max - min) + min;
}

long RandomI(long min, long max, int includeMax) {
    if (includeMax != 0) return Random(max - min + 1) + min;
    return Random(max - min) + min;
}

D3DVECTOR RandomPosXZ(const D3DVECTOR& center, float radius) {
    const float angle = UnitRand() * kTwoPi;
    const float distance = UnitRand() * radius;
    D3DVECTOR result;
    result.x = static_cast<float>(center.x +
        static_cast<float>(std::sin(static_cast<double>(angle))) * distance);
    result.y = center.y;
    result.z = static_cast<float>(center.z +
        static_cast<float>(std::cos(static_cast<double>(angle))) * distance);
    return result;
}

long GetMaxI(long value1, long value2) {
    return value1 > value2 ? value1 : value2;
}

long GetMinI(long value1, long value2) {
    return value1 < value2 ? value1 : value2;
}

float GetMaxF(float value1, float value2) {
    return value1 > value2 ? value1 : value2;
}

float GetMinF(float value1, float value2) {
    return value2 > value1 ? value1 : value2;
}

float LimitDP(float value, unsigned char decimalPlaces) {
    long factor = 0;
    switch (decimalPlaces) {
    case 0: factor = 1; break;
    case 1: factor = 10; break;
    case 2: factor = 100; break;
    case 3: factor = 1000; break;
    case 4: factor = 10000; break;
    case 5: factor = 100000; break;
    case 6: factor = 1000000; break;
    default: break;
    }
    const float scale = static_cast<float>(factor);
    const float rounded = static_cast<float>(Round(value * scale));
    return rounded / scale;
}

float AngleDifference(float angle1, float angle2) {
    angle1 = NormaliseAngle(angle1);
    angle2 = NormaliseAngle(angle2);
    float difference = FabsF(angle1 - angle2);
    if (difference > kPi) {
        if (angle2 > angle1) angle1 += kTwoPi;
        else angle1 -= kTwoPi;
        difference = FabsF(angle1 - angle2);
    }
    return difference;
}

float MakeValueCloseTo(float currentValue, float desiredValue, float weight,
                       float min, float max) {
    const float difference = FabsF(currentValue - desiredValue);
    if (min > difference) return desiredValue;

    float step = difference * weight;
    if (min > step) step = min;
    else if (step > max) step = max;

    if (desiredValue > currentValue) return currentValue + step;
    return currentValue - step;
}

float MakeAngleCloseTo(float currentAngle, float desiredAngle, float weight,
                       float min, float max) {
    currentAngle = NormaliseAngle(currentAngle);
    desiredAngle = NormaliseAngle(desiredAngle);
    const float difference = FabsF(currentAngle - desiredAngle);
    if (difference > kPi) {
        if (desiredAngle > currentAngle) currentAngle += kTwoPi;
        else currentAngle -= kTwoPi;
    }
    const float result = MakeValueCloseTo(currentAngle, desiredAngle,
                                          weight, min, max);
    return NormaliseAngle(result);
}

float MakeValueCloseTo_Constant(float currentValue, float desiredValue,
                                float unit) {
    const float difference = FabsF(currentValue - desiredValue);
    if (unit >= difference) return desiredValue;
    if (desiredValue > currentValue) return currentValue + unit;
    return currentValue - unit;
}

float MakeAngleCloseTo_Constant(float currentAngle, float desiredAngle,
                                float unit) {
    currentAngle = NormaliseAngle(currentAngle);
    desiredAngle = NormaliseAngle(desiredAngle);
    const float difference = FabsF(currentAngle - desiredAngle);
    if (difference > kPi) {
        if (desiredAngle > currentAngle) currentAngle += kTwoPi;
        else currentAngle -= kTwoPi;
    }
    return NormaliseAngle(
        MakeValueCloseTo_Constant(currentAngle, desiredAngle, unit));
}

D3DVECTOR D3DVectorMultiply(const D3DVECTOR& vector, int value) {
    const float factor = static_cast<float>(value);
    D3DVECTOR result;
    result.x = factor * vector.x;
    result.y = factor * vector.y;
    result.z = factor * vector.z;
    return result;
}

D3DVECTOR D3DVectorMultiply(const D3DVECTOR& vector, float value) {
    D3DVECTOR result;
    result.x = vector.x * value;
    result.y = vector.y * value;
    result.z = vector.z * value;
    return result;
}

D3DVECTOR D3DVectorInterpolate(const D3DVECTOR& pos1,
                               const D3DVECTOR& pos2,
                               const float& factor) {
    D3DVECTOR result;
    result.x = Interpolate(pos1.x, pos2.x, factor);
    result.y = Interpolate(pos1.y, pos2.y, factor);
    result.z = Interpolate(pos1.z, pos2.z, factor);
    return result;
}

float Interpolate(float value1, float value2, float factor) {
    return (value2 - value1) * factor + value1;
}

float NormaliseAngle(float angle) {
    if (angle != angle) return angle;
    if (angle >= kTwoPi) {
        const long revolutions = static_cast<long>(angle / kTwoPi);
        return angle - static_cast<float>(revolutions) * kTwoPi;
    }
    if (angle >= 0.0f) return angle;

    const long revolutions = static_cast<long>(angle / kTwoPi - 1.0f);
    const float normalized = angle - static_cast<float>(revolutions) * kTwoPi;
    return normalized == kTwoPi ? 0.0f : normalized;
}

float FindYaw(float dx, float dz) {
    return NormaliseAngle(Atan2F(dx, dz));
}

float FindDirectionXZ(const D3DVECTOR& source, const D3DVECTOR& target) {
    return FindYaw(target.x - source.x, target.z - source.z);
}

float FindPitch(const D3DVECTOR& source, const D3DVECTOR& target) {
    const float horizontal = ExactDistanceXZ(source, target);
    const float vertical = target.y - source.y;
    if (horizontal == 0.0f) return vertical >= 0.0f ? kHalfPi : -kHalfPi;
    return AtanF(vertical / horizontal);
}

float ApproxDistance(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    return ApproxDistanceFromComponents(v2.x - v1.x, v2.y - v1.y,
                                        v2.z - v1.z);
}

float ApproxDistanceXZ(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    return ApproxDistanceFromXZ(v2.x - v1.x, v2.z - v1.z);
}

float ExactDistance(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    const float dx = v2.x - v1.x;
    const float dy = v2.y - v1.y;
    const float dz = v2.z - v1.z;
    float squared = dx * dx;
    squared = squared + dy * dy;
    squared = squared + dz * dz;
    return SqrtF(squared);
}

float ExactDistanceXZ(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    const float dx = v2.x - v1.x;
    const float dz = v2.z - v1.z;
    return SqrtF(dx * dx + dz * dz);
}

float ExactDistanceXY(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    const float dx = v2.x - v1.x;
    const float dy = v2.y - v1.y;
    return SqrtF(dx * dx + dy * dy);
}

float ExactDistanceZY(const D3DVECTOR& v1, const D3DVECTOR& v2) {
    const float dz = v2.z - v1.z;
    const float dy = v2.y - v1.y;
    return SqrtF(dz * dz + dy * dy);
}
