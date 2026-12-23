#include "recovered_math3d.hpp"

const Matrix3D Matrix3D::Identity = Matrix3D(
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f);

const Vector3D Vector3D::Zero = {0.0f, 0.0f, 0.0f};

float Matrix3D::operator()(int row, int column) const {
    return m[row][column];
}

float MINOR(const Matrix3D& matrix,
            const int r0, const int r1, const int r2,
            const int c0, const int c1, const int c2) {
    const float a = matrix(r0, c0);
    const float b = matrix(r0, c1);
    const float c = matrix(r0, c2);
    const float d = matrix(r1, c0);
    const float e = matrix(r1, c1);
    const float f = matrix(r1, c2);
    const float g = matrix(r2, c0);
    const float h = matrix(r2, c1);
    const float i = matrix(r2, c2);

    return a * (e * i - f * h)
         - b * (d * i - f * g)
         + c * (d * h - e * g);
}

Matrix3D Matrix3D::Adjoint() const {
    Matrix3D result{};
    int rows[3];
    int columns[3];

    for (int outputRow = 0; outputRow < 4; ++outputRow) {
        for (int outputColumn = 0; outputColumn < 4; ++outputColumn) {
            int rowCount = 0;
            for (int sourceRow = 0; sourceRow < 4; ++sourceRow) {
                if (sourceRow != outputColumn) {
                    rows[rowCount++] = sourceRow;
                }
            }

            int columnCount = 0;
            for (int sourceColumn = 0; sourceColumn < 4; ++sourceColumn) {
                if (sourceColumn != outputRow) {
                    columns[columnCount++] = sourceColumn;
                }
            }

            float cofactor = MINOR(*this,
                                   rows[0], rows[1], rows[2],
                                   columns[0], columns[1], columns[2]);
            if ((outputRow + outputColumn) & 1) {
                cofactor = -cofactor;
            }
            result.m[outputRow][outputColumn] = cofactor;
        }
    }

    return result;
}

float Matrix3D::Determinant() const {
    const float c0 = MINOR(*this, 1, 2, 3, 1, 2, 3);
    const float c1 = MINOR(*this, 1, 2, 3, 0, 2, 3);
    const float c2 = MINOR(*this, 1, 2, 3, 0, 1, 3);
    const float c3 = MINOR(*this, 1, 2, 3, 0, 1, 2);

    return m[0][0] * c0 - m[0][1] * c1
         + m[0][2] * c2 - m[0][3] * c3;
}

Matrix3D operator*(float scalar, const Matrix3D& matrix) {
    Matrix3D result{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            result.m[row][column] = scalar * matrix(row, column);
        }
    }
    return result;
}

Matrix3D Matrix3D::Inverse() const {
    const Matrix3D adjoint = Adjoint();
    const float determinant = Determinant();
    return (1.0f / determinant) * adjoint;
}
