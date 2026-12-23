#include "recovered_services.hpp"

#include <cmath>

HRESULT D3DMath_MatrixInvert(D3DMATRIX& result, D3DMATRIX& source) {
    const double tolerance = static_cast<double>(1.0e-3f);
    const float* sourceValues = reinterpret_cast<const float*>(&source);
    float* resultValues = reinterpret_cast<float*>(&result);

    if (std::fabs(static_cast<double>(sourceValues[15] - 1.0f)) > tolerance ||
        std::fabs(static_cast<double>(sourceValues[3])) > tolerance ||
        std::fabs(static_cast<double>(sourceValues[7])) > tolerance ||
        std::fabs(static_cast<double>(sourceValues[11])) > tolerance) {
        return static_cast<HRESULT>(0x80070057u);
    }

    const float determinant =
        (sourceValues[5] * sourceValues[10] -
         sourceValues[6] * sourceValues[9]) * sourceValues[0] -
        (sourceValues[4] * sourceValues[10] -
         sourceValues[6] * sourceValues[8]) * sourceValues[1] +
        (sourceValues[4] * sourceValues[9] -
         sourceValues[5] * sourceValues[8]) * sourceValues[2];
    const float inverseDeterminant = 1.0f / determinant;

    resultValues[0] =
        (sourceValues[5] * sourceValues[10] -
         sourceValues[6] * sourceValues[9]) * inverseDeterminant;
    resultValues[1] =
        -(sourceValues[1] * sourceValues[10] -
          sourceValues[2] * sourceValues[9]) * inverseDeterminant;
    resultValues[2] =
        (sourceValues[1] * sourceValues[6] -
         sourceValues[2] * sourceValues[5]) * inverseDeterminant;
    resultValues[3] = 0.0f;

    resultValues[4] =
        -(sourceValues[4] * sourceValues[10] -
          sourceValues[6] * sourceValues[8]) * inverseDeterminant;
    resultValues[5] =
        (sourceValues[0] * sourceValues[10] -
         sourceValues[2] * sourceValues[8]) * inverseDeterminant;
    resultValues[6] =
        -(sourceValues[0] * sourceValues[6] -
          sourceValues[2] * sourceValues[4]) * inverseDeterminant;
    resultValues[7] = 0.0f;

    resultValues[8] =
        (sourceValues[4] * sourceValues[9] -
         sourceValues[5] * sourceValues[8]) * inverseDeterminant;
    resultValues[9] =
        -(sourceValues[0] * sourceValues[9] -
          sourceValues[1] * sourceValues[8]) * inverseDeterminant;
    resultValues[10] =
        (sourceValues[0] * sourceValues[5] -
         sourceValues[1] * sourceValues[4]) * inverseDeterminant;
    resultValues[11] = 0.0f;

    resultValues[12] =
        -(sourceValues[12] * resultValues[0] +
          sourceValues[13] * resultValues[4] +
          sourceValues[14] * resultValues[8]);
    resultValues[13] =
        -(sourceValues[12] * resultValues[1] +
          sourceValues[13] * resultValues[5] +
          sourceValues[14] * resultValues[9]);
    resultValues[14] =
        -(sourceValues[12] * resultValues[2] +
          sourceValues[13] * resultValues[6] +
          sourceValues[14] * resultValues[10]);
    resultValues[15] = 1.0f;
    return 0;
}
