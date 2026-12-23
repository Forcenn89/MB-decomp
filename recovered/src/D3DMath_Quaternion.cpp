#include "recovered_services.hpp"

#include <cmath>

void D3DMath_QuaternionFromRotation(float& x,
                                    float& y,
                                    float& z,
                                    float& w,
                                    D3DVECTOR& axis,
                                    float theta) {
    const float halfAngle = theta / 2.0f;
    x = std::sin(halfAngle) * axis.x;
    y = std::sin(halfAngle) * axis.y;
    z = std::sin(halfAngle) * axis.z;
    w = std::cos(halfAngle);
}

void D3DMath_RotationFromQuaternion(D3DVECTOR& axis,
                                    float& theta,
                                    float x,
                                    float y,
                                    float z,
                                    float w) {
    theta = std::acos(w) * 2.0f;
    const float divisor = std::sin(theta / 2.0f);
    axis.x = x / divisor;
    axis.y = y / divisor;
    axis.z = z / divisor;
}

void D3DMath_QuaternionFromAngles(float& x,
                                  float& y,
                                  float& z,
                                  float& w,
                                  float yaw,
                                  float pitch,
                                  float roll) {
    const float sinYaw = std::sin(yaw / 2.0f);
    const float sinPitch = std::sin(pitch / 2.0f);
    const float sinRoll = std::sin(roll / 2.0f);
    const float cosYaw = std::cos(yaw / 2.0f);
    const float cosPitch = std::cos(pitch / 2.0f);
    const float cosRoll = std::cos(roll / 2.0f);

    const float qx = (sinRoll * cosPitch) * cosYaw
                   - (cosRoll * sinPitch) * sinYaw;
    const float qy = (cosRoll * sinPitch) * cosYaw
                   + (sinRoll * cosPitch) * sinYaw;
    const float qz = (cosRoll * cosPitch) * sinYaw
                   - (sinRoll * sinPitch) * cosYaw;
    const float qw = (cosRoll * cosPitch) * cosYaw
                   + (sinRoll * sinPitch) * sinYaw;

    x = qx;
    y = qy;
    z = qz;
    w = qw;
}

void D3DMath_QuaternionMultiply(float& x,
                                float& y,
                                float& z,
                                float& w,
                                float x1,
                                float y1,
                                float z1,
                                float w1,
                                float x2,
                                float y2,
                                float z2,
                                float w2) {
    const float resultX = x1 * w2 + y1 * z2 - z1 * y2 + w1 * x2;
    const float resultY = (-x1) * z2 + y1 * w2 + z1 * x2 + w1 * y2;
    const float resultZ = x1 * y2 - y1 * x2 + z1 * w2 + w1 * z2;
    const float resultW = (-x1) * x2 - y1 * y2 - z1 * z2 + w1 * w2;

    x = resultX;
    y = resultY;
    z = resultZ;
    w = resultW;
}
