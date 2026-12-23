#include "recovered_services.hpp"

#include <cmath>
#include <cstring>

void D3DMath_MatrixMultiply(D3DMATRIX& result,
                           D3DMATRIX& left,
                           D3DMATRIX& right) {
    float product[16] = {};
    const float* leftValues = reinterpret_cast<const float*>(&left);
    const float* rightValues = reinterpret_cast<const float*>(&right);
    float* resultValues = reinterpret_cast<float*>(&result);

    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            for (int inner = 0; inner < 4; ++inner) {
                product[row * 4 + column] +=
                    leftValues[row * 4 + inner] *
                    rightValues[inner * 4 + column];
            }
        }
    }

    std::memcpy(resultValues, product, sizeof(product));
}

HRESULT D3DMath_VectorMatrixMultiply(D3DVECTOR& destination,
                                     D3DVECTOR& source,
                                     D3DMATRIX& matrix) {
    const float* matrixValues = reinterpret_cast<const float*>(&matrix);
    const float x = source.x * matrixValues[0]
                  + source.y * matrixValues[4]
                  + source.z * matrixValues[8]
                  + matrixValues[12];
    const float y = source.x * matrixValues[1]
                  + source.y * matrixValues[5]
                  + source.z * matrixValues[9]
                  + matrixValues[13];
    const float z = source.x * matrixValues[2]
                  + source.y * matrixValues[6]
                  + source.z * matrixValues[10]
                  + matrixValues[14];
    const float w = source.x * matrixValues[3]
                  + source.y * matrixValues[7]
                  + source.z * matrixValues[11]
                  + matrixValues[15];

    const double minimumAbsoluteW = static_cast<double>(1.0e-5f);
    if (std::fabs(static_cast<double>(w)) < minimumAbsoluteW) {
        return static_cast<HRESULT>(0x80070057u);
    }

    destination.x = x / w;
    destination.y = y / w;
    destination.z = z / w;
    return 0;
}

HRESULT D3DMath_VertexMatrixMultiply(D3DVERTEX& destination,
                                     D3DVERTEX& source,
                                     D3DMATRIX& matrix) {
    D3DVECTOR sourcePosition = MakeD3DVector(source.x, source.y, source.z);
    D3DVECTOR destinationPosition;
    HRESULT result = D3DMath_VectorMatrixMultiply(
        destinationPosition, sourcePosition, matrix);
    if (result < 0) {
        return result;
    }
    destination.x = destinationPosition.x;
    destination.y = destinationPosition.y;
    destination.z = destinationPosition.z;

    D3DVECTOR sourceNormal = MakeD3DVector(source.nx, source.ny, source.nz);
    D3DVECTOR destinationNormal;
    result = D3DMath_VectorMatrixMultiply(
        destinationNormal, sourceNormal, matrix);
    if (result >= 0) {
        destination.nx = destinationNormal.x;
        destination.ny = destinationNormal.y;
        destination.nz = destinationNormal.z;
    }
    return result;
}
