#include "recovered_services.hpp"

#include <cmath>

D3DVECTOR operator-(const D3DVECTOR& left, const D3DVECTOR& right) {
    return MakeD3DVector(left.x - right.x,
                     left.y - right.y,
                     left.z - right.z);
}

D3DVECTOR operator+(const D3DVECTOR& left, const D3DVECTOR& right) {
    return MakeD3DVector(left.x + right.x,
                     left.y + right.y,
                     left.z + right.z);
}

D3DVECTOR operator/(const D3DVECTOR& vector, float divisor) {
    return MakeD3DVector(vector.x / divisor,
                     vector.y / divisor,
                     vector.z / divisor);
}

float SquareMagnitude(const D3DVECTOR& vector) {
    return vector.x * vector.x +
           vector.y * vector.y +
           vector.z * vector.z;
}

float Magnitude(const D3DVECTOR& vector) {
    return static_cast<float>(
        std::sqrt(static_cast<double>(SquareMagnitude(vector))));
}

D3DVECTOR Normalize(const D3DVECTOR& vector) {
    return vector / Magnitude(vector);
}

