#include "recovered_services.hpp"

void D3DUtil_SetIdentityMatrix(D3DMATRIX& matrix) {
    float* values = reinterpret_cast<float*>(&matrix);
    for (int i = 0; i < 16; ++i) {
        values[i] = 0.0f;
    }

    values[0] = 1.0f;
    values[5] = 1.0f;
    values[10] = 1.0f;
    values[15] = 1.0f;
}
