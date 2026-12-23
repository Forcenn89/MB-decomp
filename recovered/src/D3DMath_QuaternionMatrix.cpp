#include "recovered_services.hpp"

#include <cmath>

void D3DMath_MatrixFromQuaternion(D3DMATRIX& matrix,
                                  float x,
                                  float y,
                                  float z,
                                  float w) {
    const float xx = x * x;
    const float yy = y * y;
    const float zz = z * z;
    const float xy = x * y;
    const float xz = x * z;
    const float yz = y * z;
    const float wx = w * x;
    const float wy = w * y;
    const float wz = w * z;

    float* values = reinterpret_cast<float*>(&matrix);
    values[0] = 1.0f - 2.0f * (yy + zz);
    values[1] = 2.0f * (xy - wz);
    values[2] = 2.0f * (xz + wy);
    values[3] = 0.0f;
    values[4] = 2.0f * (xy + wz);
    values[5] = 1.0f - 2.0f * (xx + zz);
    values[6] = 2.0f * (yz - wx);
    values[7] = 0.0f;
    values[8] = 2.0f * (xz - wy);
    values[9] = 2.0f * (yz + wx);
    values[10] = 1.0f - 2.0f * (xx + yy);
    values[11] = 0.0f;
    values[12] = 0.0f;
    values[13] = 0.0f;
    values[14] = 0.0f;
    values[15] = 1.0f;
}

void D3DMath_QuaternionFromMatrix(float& x,
                                  float& y,
                                  float& z,
                                  float& w,
                                  D3DMATRIX& matrix) {
    const float* values = reinterpret_cast<const float*>(&matrix);
    const float trace = values[0] + values[5] + values[10];
    if (trace > 0.0f) {
        const float root = std::sqrt(trace + values[15]);
        const float denominator = 2.0f * root;
        x = (values[6] - values[9]) / denominator;
        y = (values[8] - values[2]) / denominator;
        z = (values[1] - values[4]) / denominator;
        w = 0.5f * root;
    }

    const float qx = x;
    const float qy = y;
    const float qz = z;
    const float qw = w;
    D3DMath_MatrixFromQuaternion(matrix, qx, qy, qz, qw);
}

void D3DMath_QuaternionSlerp(float& x,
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
                             float w2,
                             float factor) {
    float cosine = x1 * x2 + y1 * y2 + z1 * z2 + w1 * w2;
    if (cosine < 0.0f) {
        cosine = -cosine;
        x2 = -x2;
        y2 = -y2;
        z2 = -z2;
        w2 = -w2;
    }

    float weight1 = 1.0f - factor;
    float weight2 = factor;
    if (1.0f - cosine > 0.001f) {
        const float angle = std::acos(cosine);
        const float sinAngle = std::sin(angle);
        weight1 = std::sin((1.0f - factor) * angle) / sinAngle;
        weight2 = std::sin(factor * angle) / sinAngle;
    }

    const float outX = weight1 * x1 + weight2 * x2;
    const float outY = weight1 * y1 + weight2 * y2;
    const float outZ = weight1 * z1 + weight2 * z2;
    const float outW = weight1 * w1 + weight2 * w2;
    x = outX;
    y = outY;
    z = outZ;
    w = outW;
}
