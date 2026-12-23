#include "recovered_services.hpp"

#include <cfloat>
#include <cmath>

namespace {

constexpr HRESULT kInvalidArgument = static_cast<HRESULT>(0x80070057u);
constexpr float kVectorTolerance = 1.0e-6f;

void StoreFloat(void* object, unsigned offset, float value) {
    *reinterpret_cast<float*>(static_cast<BYTE*>(object) + offset) = value;
}

void SetIdentity(D3DMATRIX& matrix) {
    float* elements = reinterpret_cast<float*>(&matrix);
    for (unsigned i = 0; i < 16; ++i) elements[i] = 0.0f;
    elements[0] = 1.0f;
    elements[5] = 1.0f;
    elements[10] = 1.0f;
    elements[15] = 1.0f;
}

D3DVECTOR Subtract(const D3DVECTOR& left, const D3DVECTOR& right) {
    return MakeD3DVector(left.x - right.x, left.y - right.y, left.z - right.z);
}

D3DVECTOR Scale(const D3DVECTOR& vector, float scale) {
    return MakeD3DVector(vector.x * scale, vector.y * scale, vector.z * scale);
}

float Dot(const D3DVECTOR& left, const D3DVECTOR& right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

float VectorMagnitude(const D3DVECTOR& vector) {
    return ::sqrtf(Dot(vector, vector));
}

D3DVECTOR Normalize(const D3DVECTOR& vector, float magnitude) {
    return MakeD3DVector(vector.x / magnitude,
                     vector.y / magnitude,
                     vector.z / magnitude);
}

D3DVECTOR Cross(const D3DVECTOR& left, const D3DVECTOR& right) {
    return MakeD3DVector(left.y * right.z - left.z * right.y,
                     left.z * right.x - left.x * right.z,
                     left.x * right.y - left.y * right.x);
}

} // namespace

const char* D3DUtil_GetDXSDKMediaPath() {
    static char emptyPath[4]{};
    static char mediaPath[512]{};
    HKEY key = nullptr;
    DWORD size = sizeof(mediaPath);
    DWORD type = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "Software\\Microsoft\\DirectX",
                      0, 0x00020019u, &key) != 0)
        return emptyPath;

    const LONG queryResult = RegQueryValueExA(
        key, "DXSDK Samples Path", nullptr, &type,
        reinterpret_cast<BYTE*>(mediaPath), &size);
    RegCloseKey(key);
    if (queryResult != 0) return emptyPath;

    lstrcatA(mediaPath, "\\D3DIM\\Media\\");
    return mediaPath;
}

void D3DUtil_InitMaterial(D3DMATERIAL7& material,
                          float red, float green, float blue, float alpha) {
    BYTE* bytes = reinterpret_cast<BYTE*>(&material);
    for (unsigned i = 0; i < 0x44u; ++i) bytes[i] = 0;

    StoreFloat(&material, 0x00, red);
    StoreFloat(&material, 0x04, green);
    StoreFloat(&material, 0x08, blue);
    StoreFloat(&material, 0x0c, alpha);
    StoreFloat(&material, 0x10, red);
    StoreFloat(&material, 0x14, green);
    StoreFloat(&material, 0x18, blue);
    StoreFloat(&material, 0x1c, alpha);
}

void D3DUtil_InitLight(D3DLIGHT7& light, D3DLIGHTTYPE type,
                       float x, float y, float z) {
    D3DUtil_InitLight(light, type, 1.0f, 1.0f, x, y, z);
}

void D3DUtil_InitLight(D3DLIGHT7& light, D3DLIGHTTYPE type,
                       float diffuse, float specular,
                       float x, float y, float z) {
    BYTE* bytes = reinterpret_cast<BYTE*>(&light);
    for (unsigned i = 0; i < 0x68u; ++i) bytes[i] = 0;
    *reinterpret_cast<DWORD*>(bytes) = static_cast<DWORD>(type);

    StoreFloat(&light, 0x04, diffuse);
    StoreFloat(&light, 0x08, diffuse);
    StoreFloat(&light, 0x0c, diffuse);
    StoreFloat(&light, 0x14, specular);
    StoreFloat(&light, 0x18, specular);
    StoreFloat(&light, 0x1c, specular);

    StoreFloat(&light, 0x34, x);
    StoreFloat(&light, 0x38, y);
    StoreFloat(&light, 0x3c, z);
    StoreFloat(&light, 0x40, x);
    StoreFloat(&light, 0x44, y);
    StoreFloat(&light, 0x48, z);
    StoreFloat(&light, 0x4c, static_cast<float>(::sqrt(FLT_MAX)));
    StoreFloat(&light, 0x54, 1.0f);
}

HRESULT D3DUtil_SetViewMatrix(D3DMATRIX& matrix,
                              D3DVECTOR& eye,
                              D3DVECTOR& lookAt,
                              D3DVECTOR& up) {
    D3DVECTOR forward = Subtract(lookAt, eye);
    float length = VectorMagnitude(forward);
    if (length < kVectorTolerance) return kInvalidArgument;
    forward = Normalize(forward, length);

    D3DVECTOR correctedUp = Subtract(up, Scale(forward, Dot(forward, up)));
    length = VectorMagnitude(correctedUp);
    if (length < kVectorTolerance) {
        const D3DVECTOR worldUp = MakeD3DVector(0.0f, 1.0f, 0.0f);
        correctedUp = Subtract(worldUp, Scale(forward, forward.y));
        length = VectorMagnitude(correctedUp);
        if (length < kVectorTolerance) return kInvalidArgument;
    }
    correctedUp = Normalize(correctedUp, length);
    const D3DVECTOR right = Cross(correctedUp, forward);

    SetIdentity(matrix);
    float* elements = reinterpret_cast<float*>(&matrix);
    elements[0] = right.x;
    elements[1] = correctedUp.x;
    elements[2] = forward.x;
    elements[4] = right.y;
    elements[5] = correctedUp.y;
    elements[6] = forward.y;
    elements[8] = right.z;
    elements[9] = correctedUp.z;
    elements[10] = forward.z;
    elements[12] = -Dot(right, eye);
    elements[13] = -Dot(correctedUp, eye);
    elements[14] = -Dot(forward, eye);
    return S_OK;
}

HRESULT D3DUtil_SetProjectionMatrix(D3DMATRIX& matrix,
                                    float fieldOfView,
                                    float aspect,
                                    float nearPlane,
                                    float farPlane) {
    const float depth = farPlane - nearPlane;
    if (std::fabs(static_cast<double>(depth)) < 1.0e-6)
        return kInvalidArgument;

    const float halfAngle = fieldOfView / 2.0f;
    if (std::fabs(std::sin(static_cast<double>(halfAngle))) < 1.0e-6)
        return kInvalidArgument;

    const float cosine = ::cosf(halfAngle);
    const float sine = ::sinf(halfAngle);
    const float horizontalScale = (cosine / sine) * aspect;
    const float verticalScale = (cosine / sine) * 1.0f;
    const float depthScale = farPlane / depth;

    float* elements = reinterpret_cast<float*>(&matrix);
    for (unsigned i = 0; i < 16; ++i) elements[i] = 0.0f;
    elements[0] = horizontalScale;
    elements[5] = verticalScale;
    elements[10] = depthScale;
    elements[11] = 1.0f;
    elements[14] = (-depthScale) * nearPlane;
    return S_OK;
}

void D3DUtil_SetRotateXMatrix(D3DMATRIX& matrix, float radians) {
    SetIdentity(matrix);
    const float sine = ::sinf(radians);
    const float cosine = ::cosf(radians);
    float* elements = reinterpret_cast<float*>(&matrix);
    elements[5] = cosine;
    elements[6] = sine;
    elements[9] = -sine;
    elements[10] = cosine;
}

void D3DUtil_SetRotateYMatrix(D3DMATRIX& matrix, float radians) {
    SetIdentity(matrix);
    const float sine = ::sinf(radians);
    const float cosine = ::cosf(radians);
    float* elements = reinterpret_cast<float*>(&matrix);
    elements[0] = cosine;
    elements[2] = -sine;
    elements[8] = sine;
    elements[10] = cosine;
}

void D3DUtil_SetRotateZMatrix(D3DMATRIX& matrix, float radians) {
    SetIdentity(matrix);
    const float sine = ::sinf(radians);
    const float cosine = ::cosf(radians);
    float* elements = reinterpret_cast<float*>(&matrix);
    elements[0] = cosine;
    elements[1] = sine;
    elements[4] = -sine;
    elements[5] = cosine;
}

void D3DUtil_SetRotationMatrix(D3DMATRIX& matrix,
                               D3DVECTOR& direction,
                               float radians) {
    const float cosine = ::cosf(radians);
    const float sine = ::sinf(radians);
    const float length = VectorMagnitude(direction);
    const D3DVECTOR axis = Normalize(direction, length);
    const float oneMinusCosine = 1.0f - cosine;
    const float x = axis.x;
    const float y = axis.y;
    const float z = axis.z;

    float* elements = reinterpret_cast<float*>(&matrix);
    elements[0] = x * x * oneMinusCosine + cosine;
    elements[1] = x * y * oneMinusCosine - z * sine;
    elements[2] = x * z * oneMinusCosine + y * sine;
    elements[3] = 0.0f;
    elements[4] = x * y * oneMinusCosine + z * sine;
    elements[5] = y * y * oneMinusCosine + cosine;
    elements[6] = y * z * oneMinusCosine - x * sine;
    elements[7] = 0.0f;
    elements[8] = x * z * oneMinusCosine - y * sine;
    elements[9] = y * z * oneMinusCosine + x * sine;
    elements[10] = z * z * oneMinusCosine + cosine;
    elements[11] = 0.0f;
    elements[12] = 0.0f;
    elements[13] = 0.0f;
    elements[14] = 0.0f;
    elements[15] = 1.0f;
}

HRESULT _DbgOut(char* sourceFile, DWORD line, HRESULT result, char* message) {
    char buffer[256];
    wsprintfA(buffer, "%s(%ld): ", sourceFile, static_cast<LONG>(line));
    OutputDebugStringA(buffer);
    OutputDebugStringA(message);
    if (result != 0) {
        wsprintfA(buffer, "(hr=%08lx)\n", static_cast<unsigned long>(result));
        OutputDebugStringA(buffer);
    }
    OutputDebugStringA("\n");
    return result;
}

D3DVECTOR operator*(float scale, const D3DVECTOR& vector) {
    return MakeD3DVector(scale * vector.x, scale * vector.y, scale * vector.z);
}

float DotProduct(const D3DVECTOR& left, const D3DVECTOR& right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}
