#include "recovered_services.hpp"

_D3DMATRIX::_D3DMATRIX() {}

_D3DMATRIX::_D3DMATRIX(float m00, float m01, float m02, float m03,
                       float m10, float m11, float m12, float m13,
                       float m20, float m21, float m22, float m23,
                       float m30, float m31, float m32, float m33) {
    float* elements = reinterpret_cast<float*>(this);
    const float values[16] = {
        m00, m01, m02, m03,
        m10, m11, m12, m13,
        m20, m21, m22, m23,
        m30, m31, m32, m33
    };
    for (unsigned int i = 0; i < 16; ++i) elements[i] = values[i];
}

_D3DVECTOR::_D3DVECTOR() {}

_D3DVECTOR::_D3DVECTOR(float xValue, float yValue, float zValue)
    : x(xValue), y(yValue), z(zValue) {}

float& _D3DVECTOR::operator[](int index) {
    return reinterpret_cast<float*>(this)[index];
}

const float& _D3DVECTOR::operator[](int index) const {
    return reinterpret_cast<const float*>(this)[index];
}
