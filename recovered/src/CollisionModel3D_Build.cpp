#include "recovered_collision_model.hpp"

CollisionModel3D::CollisionModel3D() = default;

CollisionModel3D::~CollisionModel3D() {}

CollisionModel3DImpl::CollisionModel3DImpl(bool isStatic)
    : m_Triangles(),
      m_Root(Vector3D::Zero, Vector3D::Zero, 0),
      m_Transform(Matrix3D::Identity),
      m_InvTransform(Matrix3D::Identity),
      m_ColTri1(Vector3D::Zero, Vector3D::Zero, Vector3D::Zero),
      m_ColTri2(Vector3D::Zero, Vector3D::Zero, Vector3D::Zero),
      m_iColTri1(0),
      m_iColTri2(0),
      m_ColPoint(),
      m_Final(false),
      m_Static(isStatic) {}

CollisionModel3DImpl::~CollisionModel3DImpl() {}

void CollisionModel3DImpl::setTriangleNumber(int number) {
    if (!m_Final) {
        m_Triangles.reserve(static_cast<std::size_t>(number));
    }
}

void CollisionModel3DImpl::addTriangle(float x1, float y1, float z1,
                                        float x2, float y2, float z2,
                                        float x3, float y3, float z3) {
    addTriangle(Vector3D(x1, y1, z1), Vector3D(x2, y2, z2),
                Vector3D(x3, y3, z3));
}

void CollisionModel3DImpl::addTriangle(float* first, float* second,
                                        float* third) {
    addTriangle(Vector3D(first[0], first[1], first[2]),
                Vector3D(second[0], second[1], second[2]),
                Vector3D(third[0], third[1], third[2]));
}

void CollisionModel3DImpl::addTriangle(const Vector3D& first,
                                        const Vector3D& second,
                                        const Vector3D& third) {
    if (m_Final) {
        throw Inconsistency();
    }
    m_Triangles.push_back(BoxedTriangle(first, second, third));
}

void CollisionModel3DImpl::finalize() {
    if (m_Final) {
        throw Inconsistency();
    }

    m_Final = true;
    const int triangleCount = static_cast<int>(m_Triangles.size());
    for (int index = 0; index < triangleCount; ++index) {
        m_Root.m_Boxes.push_back(&m_Triangles[static_cast<std::size_t>(index)]);
    }

    int treeDepth = 0;
    for (int count = triangleCount; count > 0; count >>= 1) {
        ++treeDepth;
    }
    m_Root.m_logdepth = static_cast<int>(treeDepth * 1.5f);
    // Even a flat tree must enclose all of its triangles.
    Vector3D center;
    m_Root.recalcBounds(center);
}

void CollisionModel3DImpl::setTransform(float* matrix) {
    setTransform(Matrix3D(
        matrix[0], matrix[1], matrix[2], matrix[3],
        matrix[4], matrix[5], matrix[6], matrix[7],
        matrix[8], matrix[9], matrix[10], matrix[11],
        matrix[12], matrix[13], matrix[14], matrix[15]));
}

void CollisionModel3DImpl::setTransform(const Matrix3D& matrix) {
    m_Transform = matrix;
    if (m_Static) {
        m_InvTransform = m_Transform.Inverse();
    }
}

CollisionModel3D* newCollisionModel3D(bool isStatic) {
    return new CollisionModel3DImpl(isStatic);
}
