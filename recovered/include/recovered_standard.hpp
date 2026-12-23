#pragma once

#include "recovered_application.hpp"

// The original Windows x86 declaration uses a 32-bit long.
long Round(float value);

void Randomize();
long Random(long value);
float UnitRand();
float RandomF(float min, float max);
long RandomI(long min, long max, int includeMax);
D3DVECTOR RandomPosXZ(const D3DVECTOR& center, float radius);
long GetMaxI(long value1, long value2);
long GetMinI(long value1, long value2);
float GetMaxF(float value1, float value2);
float GetMinF(float value1, float value2);
float LimitDP(float value, unsigned char decimalPlaces);
float AngleDifference(float angle1, float angle2);
float MakeValueCloseTo(float currentValue, float desiredValue, float weight,
                       float min, float max);
float MakeAngleCloseTo(float currentAngle, float desiredAngle, float weight,
                       float min, float max);
float MakeValueCloseTo_Constant(float currentValue, float desiredValue,
                                float unit);
float MakeAngleCloseTo_Constant(float currentAngle, float desiredAngle,
                                float unit);
D3DVECTOR D3DVectorMultiply(const D3DVECTOR& vector, int value);
D3DVECTOR D3DVectorMultiply(const D3DVECTOR& vector, float value);
D3DVECTOR D3DVectorInterpolate(const D3DVECTOR& pos1, const D3DVECTOR& pos2,
                               const float& factor);
float Interpolate(float value1, float value2, float factor);
float NormaliseAngle(float angle);
float FindYaw(float dx, float dz);
float FindDirectionXZ(const D3DVECTOR& source, const D3DVECTOR& target);
float FindPitch(const D3DVECTOR& source, const D3DVECTOR& target);
float ApproxDistance(const D3DVECTOR& v1, const D3DVECTOR& v2);
float ApproxDistanceXZ(const D3DVECTOR& v1, const D3DVECTOR& v2);
float ExactDistance(const D3DVECTOR& v1, const D3DVECTOR& v2);
float ExactDistanceXZ(const D3DVECTOR& v1, const D3DVECTOR& v2);
float ExactDistanceXY(const D3DVECTOR& v1, const D3DVECTOR& v2);
float ExactDistanceZY(const D3DVECTOR& v1, const D3DVECTOR& v2);
