#include "recovered_collision_model.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>

#if !defined(_WIN32)
#include <chrono>
#endif

struct Check {
    BoxTreeNode* m_first;
    BoxTreeNode* m_second;
    int depth;

    Check();
};

Check::Check() {}

namespace {

std::uint32_t CollisionTickCount() {
#if defined(_WIN32)
    return static_cast<std::uint32_t>(::GetTickCount());
#else
    using Clock = std::chrono::steady_clock;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now().time_since_epoch()).count());
#endif
}

Vector3D ReadVector3(const float* values) {
    return Vector3D(values[0], values[1], values[2]);
}

void WriteVector3(float* values, const Vector3D& vector) {
    values[0] = vector.x;
    values[1] = vector.y;
    values[2] = vector.z;
}

void WriteTriangle(float* values, const Triangle& triangle,
                   const Matrix3D* transform) {
    const Vector3D first = transform ? Transform(triangle.v1, *transform)
                                     : triangle.v1;
    const Vector3D second = transform ? Transform(triangle.v2, *transform)
                                      : triangle.v2;
    const Vector3D third = transform ? Transform(triangle.v3, *transform)
                                     : triangle.v3;
    WriteVector3(values, first);
    WriteVector3(values + 3, second);
    WriteVector3(values + 6, third);
}

} // namespace

Matrix3D operator*(const Matrix3D& left, const Matrix3D& right) {
    Matrix3D result{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float value = 0.0f;
            for (int inner = 0; inner < 4; ++inner) {
                value += left.m[row][inner] * right.m[inner][column];
            }
            result.m[row][column] = value;
        }
    }
    return result;
}

Matrix3D& Matrix3D::operator*=(const Matrix3D& right) {
    *this = *this * right;
    return *this;
}

Vector3D rotateVector(const Vector3D& value, const Matrix3D& matrix) {
    return Vector3D(
        value.x * matrix.m[0][0] + value.y * matrix.m[1][0] +
            value.z * matrix.m[2][0],
        value.x * matrix.m[0][1] + value.y * matrix.m[1][1] +
            value.z * matrix.m[2][1],
        value.x * matrix.m[0][2] + value.y * matrix.m[1][2] +
            value.z * matrix.m[2][2]);
}

float Box::getVolume() const {
    return m_Size.x * m_Size.y * m_Size.z;
}

int CollisionModel3DImpl::getTriangleIndex(BoxedTriangle* triangle) {
    return static_cast<int>(triangle - m_Triangles.data());
}

bool CollisionModel3DImpl::collision(CollisionModel3D* other,
                                     int accuracyDepth,
                                     int maxProcessingTime,
                                     float* otherTransform) {
    m_ColType = Models;
    CollisionModel3DImpl* otherModel =
        static_cast<CollisionModel3DImpl*>(other);
    if (!m_Final || !otherModel->m_Final) {
        throw Inconsistency();
    }

    Matrix3D relativeTransform;
    if (otherTransform == nullptr) {
        relativeTransform = otherModel->m_Transform;
    } else {
        relativeTransform = Matrix3D(
            otherTransform[0], otherTransform[1], otherTransform[2], otherTransform[3],
            otherTransform[4], otherTransform[5], otherTransform[6], otherTransform[7],
            otherTransform[8], otherTransform[9], otherTransform[10], otherTransform[11],
            otherTransform[12], otherTransform[13], otherTransform[14], otherTransform[15]);
    }
    if (m_Static) {
        relativeTransform *= m_InvTransform;
    } else {
        relativeTransform *= m_Transform.Inverse();
    }
    RotationState rotation(relativeTransform);

    if (accuracyDepth < 0) {
        accuracyDepth = 0x00ffffff;
    }
    if (maxProcessingTime == 0) {
        maxProcessingTime = 0x00ffffff;
    }
    (void)accuracyDepth; // The original implementation reserves but does not use it.

    const std::uint32_t beginTime = CollisionTickCount();
    const unsigned int triangleCount = Max<unsigned int>(
        static_cast<unsigned int>(m_Triangles.size()),
        static_cast<unsigned int>(otherModel->m_Triangles.size()));
    int allocated = static_cast<int>(
        Max<unsigned int>(64U, triangleCount >> 4U));
    std::vector<Check> checks(static_cast<std::size_t>(allocated));

    int queueIndex = 1;
    Check& root = checks[0];
    root.m_first = &m_Root;
    root.depth = 0;
    root.m_second = &otherModel->m_Root;

    while (queueIndex > 0) {
        if (queueIndex > (allocated / 2)) {
            Check empty;
            checks.insert(checks.end(), static_cast<std::size_t>(allocated), empty);
            allocated *= 2;
        }

        const std::uint32_t endTime = CollisionTickCount();
        if (endTime >= beginTime + static_cast<std::uint32_t>(maxProcessingTime)) {
            throw TimeoutExpired();
        }

        Check& current = checks[static_cast<std::size_t>(--queueIndex)];
        BoxTreeNode* first = current.m_first;
        BoxTreeNode* second = current.m_second;
        assert(first != nullptr);
        assert(second != nullptr);

        if (!first->intersect(*second, rotation)) {
            continue;
        }

        const int firstTriangleCount = first->getTrianglesNumber();
        const int secondTriangleCount = second->getTrianglesNumber();
        if (firstTriangleCount > 0 && secondTriangleCount > 0) {
            for (int secondIndex = 0; secondIndex < secondTriangleCount;
                 ++secondIndex) {
                BoxedTriangle* secondBoxed = second->getTriangle(secondIndex);
                const Triangle transformedSecond(
                    Transform(secondBoxed->v1, rotation.t),
                    Transform(secondBoxed->v2, rotation.t),
                    Transform(secondBoxed->v3, rotation.t));
                for (int firstIndex = 0; firstIndex < firstTriangleCount;
                     ++firstIndex) {
                    BoxedTriangle* firstBoxed = first->getTriangle(firstIndex);
                    if (transformedSecond.intersect(*firstBoxed)) {
                        m_ColTri1 = *firstBoxed;
                        m_iColTri1 = getTriangleIndex(firstBoxed);
                        m_ColTri2 = transformedSecond;
                        m_iColTri2 = otherModel->getTriangleIndex(secondBoxed);
                        return true;
                    }
                }
            }
            continue;
        }

        if (first->getSonsNumber() == 0) {
            BoxTreeNode* firstChild = second->getSon(0);
            BoxTreeNode* secondChild = second->getSon(1);
            assert(firstChild != nullptr);
            assert(secondChild != nullptr);

            Check& left = checks[static_cast<std::size_t>(queueIndex++)];
            left.m_first = first;
            left.m_second = firstChild;
            Check& right = checks[static_cast<std::size_t>(queueIndex++)];
            right.m_first = first;
            right.m_second = secondChild;
        } else if (second->getSonsNumber() == 0) {
            BoxTreeNode* firstChild = first->getSon(0);
            BoxTreeNode* secondChild = first->getSon(1);
            assert(firstChild != nullptr);
            assert(secondChild != nullptr);

            Check& left = checks[static_cast<std::size_t>(queueIndex++)];
            left.m_first = firstChild;
            left.m_second = second;
            Check& right = checks[static_cast<std::size_t>(queueIndex++)];
            right.m_first = secondChild;
            right.m_second = second;
        } else if (first->getVolume() > second->getVolume()) {
            BoxTreeNode* firstChild = first->getSon(0);
            BoxTreeNode* secondChild = first->getSon(1);
            assert(firstChild != nullptr);
            assert(secondChild != nullptr);

            Check& left = checks[static_cast<std::size_t>(queueIndex++)];
            left.m_first = firstChild;
            left.m_second = second;
            Check& right = checks[static_cast<std::size_t>(queueIndex++)];
            right.m_first = secondChild;
            right.m_second = second;
        } else {
            BoxTreeNode* firstChild = second->getSon(0);
            BoxTreeNode* secondChild = second->getSon(1);
            assert(firstChild != nullptr);
            assert(secondChild != nullptr);

            Check& left = checks[static_cast<std::size_t>(queueIndex++)];
            left.m_first = first;
            left.m_second = firstChild;
            Check& right = checks[static_cast<std::size_t>(queueIndex++)];
            right.m_first = first;
            right.m_second = secondChild;
        }
    }
    return false;
}

bool CollisionModel3DImpl::rayCollision(float* origin, float* direction,
                                         bool closest, float segmentMinimum,
                                         float segmentMaximum) {
    float minimumParameter = 9.0e9f;
    float parameter = 0.0f;
    Vector3D collisionPoint;
    m_ColType = Ray;

    Vector3D localOrigin;
    Vector3D localDirection;
    if (m_Static) {
        localOrigin = Transform(ReadVector3(origin), m_InvTransform);
        localDirection = rotateVector(ReadVector3(direction), m_InvTransform);
    } else {
        const Matrix3D inverse = m_Transform.Inverse();
        localOrigin = Transform(ReadVector3(origin), inverse);
        localDirection = rotateVector(ReadVector3(direction), inverse);
    }

    if (segmentMinimum != 0.0f) {
        localOrigin += segmentMinimum * localDirection;
        segmentMaximum -= segmentMinimum;
        segmentMinimum = 0.0f;
    }
    if (segmentMaximum < segmentMinimum) {
        localDirection = -localDirection;
        segmentMaximum = -segmentMaximum;
    }

    std::vector<BoxTreeNode*> checks;
    checks.push_back(&m_Root);
    while (!checks.empty()) {
        BoxTreeNode* node = checks.back();
        checks.pop_back();
        if (!node->intersect(localOrigin, localDirection, segmentMaximum)) {
            continue;
        }

        int sons = node->getSonsNumber();
        if (sons != 0) {
            while (sons != 0) {
                --sons;
                checks.push_back(node->getSon(sons));
            }
            continue;
        }

        int triangleCount = node->getTrianglesNumber();
        while (triangleCount != 0) {
            --triangleCount;
            BoxedTriangle* boxed = node->getTriangle(triangleCount);
            Triangle* triangle = static_cast<Triangle*>(boxed);
            if (!triangle->intersect(localOrigin, localDirection,
                                     collisionPoint, parameter,
                                     segmentMaximum)) {
                continue;
            }

            if (closest) {
                if (parameter < minimumParameter) {
                    minimumParameter = parameter;
                    m_ColTri1 = *boxed;
                    m_iColTri1 = getTriangleIndex(boxed);
                    m_ColPoint = collisionPoint;
                }
            } else {
                m_ColTri1 = *boxed;
                m_iColTri1 = getTriangleIndex(boxed);
                m_ColPoint = collisionPoint;
                return true;
            }
        }
    }

    return closest && minimumParameter < 9.0e9f;
}

bool CollisionModel3DImpl::sphereCollision(float* origin, float radius) {
    m_ColType = Sphere;
    Vector3D localOrigin;
    if (m_Static) {
        localOrigin = Transform(ReadVector3(origin), m_InvTransform);
    } else {
        const Matrix3D inverse = m_Transform.Inverse();
        localOrigin = Transform(ReadVector3(origin), inverse);
    }

    std::vector<BoxTreeNode*> checks;
    checks.push_back(&m_Root);
    while (!checks.empty()) {
        BoxTreeNode* node = checks.back();
        checks.pop_back();
        if (!node->intersect(localOrigin, radius)) {
            continue;
        }

        int sons = node->getSonsNumber();
        if (sons != 0) {
            while (sons != 0) {
                --sons;
                checks.push_back(node->getSon(sons));
            }
            continue;
        }

        int triangleCount = node->getTrianglesNumber();
        while (triangleCount != 0) {
            --triangleCount;
            BoxedTriangle* boxed = node->getTriangle(triangleCount);
            Triangle* triangle = static_cast<Triangle*>(boxed);
            if (triangle->intersect(localOrigin, radius, m_ColPoint)) {
                m_ColTri1 = *boxed;
                m_iColTri1 = getTriangleIndex(boxed);
                return true;
            }
        }
    }
    return false;
}

bool CollisionModel3DImpl::getCollidingTriangles(float* first, float* second,
                                                  bool modelSpace) {
    const Matrix3D* worldTransform = modelSpace ? nullptr : &m_Transform;
    if (first != nullptr) {
        WriteTriangle(first, m_ColTri1, worldTransform);
    }
    if (second != nullptr) {
        WriteTriangle(second, m_ColTri2, worldTransform);
    }
    return true;
}

bool CollisionModel3DImpl::getCollidingTriangles(int& first, int& second) {
    first = m_iColTri1;
    second = m_iColTri2;
    return true;
}

bool CollisionModel3DImpl::getCollisionPoint(float* point, bool modelSpace) {
    Vector3D collisionPoint;
    switch (m_ColType) {
    case Models:
        collisionPoint = my_tri_tri_intersect(m_ColTri1, m_ColTri2);
        break;
    case Sphere:
    case Ray:
        collisionPoint = m_ColPoint;
        break;
    default:
        collisionPoint = Vector3D::Zero;
        break;
    }
    if (!modelSpace) {
        collisionPoint = Transform(collisionPoint, m_Transform);
    }
    WriteVector3(point, collisionPoint);
    return true;
}

bool SphereRayCollision(float* center, float radius, float* origin,
                        float* direction, float* point) {
    const Vector3D sphereCenter = ReadVector3(center);
    const Vector3D rayOrigin = ReadVector3(origin);
    const Vector3D rayDirection = ReadVector3(direction).Normalized();
    const Vector3D originToCenter = sphereCenter - rayOrigin;
    const float projection = originToCenter * rayDirection;
    const float discriminant = radius * radius -
        (originToCenter * originToCenter - projection * projection);
    if (discriminant < 0.0f) {
        return false;
    }

    const float distance = std::sqrt(discriminant);
    WriteVector3(point, rayOrigin + (projection - distance) * rayDirection);
    return true;
}

bool SphereSphereCollision(float* firstCenter, float firstRadius,
                           float* secondCenter, float secondRadius) {
    const Vector3D first = ReadVector3(firstCenter);
    const Vector3D second = ReadVector3(secondCenter);
    const float distanceSquared = (second - first).SquareMagnitude();
    const float radiusSum = firstRadius + secondRadius;
    return distanceSquared < radiusSum * radiusSum;
}
