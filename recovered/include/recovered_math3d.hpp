#pragma once

// Layout recovered from the Mage Bros. PDB: Matrix3D is a row-major 4x4
// matrix (64 bytes). This header declares only the members reconstructed here.
struct Matrix3D {
    float m[4][4];

    static const Matrix3D Identity;

    Matrix3D() = default;
    constexpr Matrix3D(float f11, float f12, float f13, float f14,
                       float f21, float f22, float f23, float f24,
                       float f31, float f32, float f33, float f34,
                       float f41, float f42, float f43, float f44)
        : m{{f11, f12, f13, f14},
            {f21, f22, f23, f24},
            {f31, f32, f33, f34},
            {f41, f42, f43, f44}} {}

    Matrix3D Inverse() const;
    Matrix3D Adjoint() const;
    float Determinant() const;
    float& operator()(int row, int column);
    float operator()(int row, int column) const;
    Matrix3D& operator*=(const Matrix3D& right);
};

struct Vector3D {
    float x;
    float y;
    float z;

    static const Vector3D Zero;

    Vector3D();
    Vector3D(const Vector3D& value);
    Vector3D(float X, float Y, float Z);
    Vector3D& operator+=(const Vector3D& value);
    Vector3D& operator*=(float scalar);
    Vector3D& operator/=(float scalar);
    float& operator[](int index);
    float operator[](int index) const;
    Vector3D operator-() const;
    float SquareMagnitude() const;
    float Magnitude() const;
    Vector3D Normalized() const;
};

Vector3D operator*(float scalar, const Vector3D& value);
float operator*(const Vector3D& left, const Vector3D& right);
Vector3D operator-(const Vector3D& left, const Vector3D& right);
Vector3D operator+(const Vector3D& left, const Vector3D& right);
Vector3D CrossProduct(const Vector3D& left, const Vector3D& right);
Vector3D Transform(const Vector3D& value, const Matrix3D& matrix);
float DotWithCol(const Vector3D& value, const struct Matrix3& matrix, int column);
bool IsZero(float value);
float flabs(float value);

struct Matrix3 {
    float m[3][3];

    float& operator()(int row, int column);
    float operator()(int row, int column) const;
    Vector3D& baseRow(int row);
};

Matrix3D operator*(float scalar, const Matrix3D& matrix);
Matrix3D operator*(const Matrix3D& left, const Matrix3D& right);
Vector3D rotateVector(const Vector3D& value, const Matrix3D& matrix);

float MINOR(const Matrix3D& matrix,
            const int r0, const int r1, const int r2,
            const int c0, const int c1, const int c2);
