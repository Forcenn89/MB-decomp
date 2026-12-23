#pragma once

#include "recovered_geometry.hpp"
#include "recovered_services.hpp"

#include <vector>

class Inconsistency {};
class TimeoutExpired {};

bool SphereRayCollision(float* center, float radius, float* origin,
                        float* direction, float* point);
bool SphereSphereCollision(float* firstCenter, float firstRadius,
                           float* secondCenter, float secondRadius);

// CollisionModel3D's interface is declared in recovered_services.hpp.  These
// members follow the PDB layout for the implementation object in coldet_bld.obj.
class CollisionModel3DImpl final : public CollisionModel3D {
public:
    explicit CollisionModel3DImpl(bool isStatic);
    ~CollisionModel3DImpl() override;

    void setTriangleNumber(int number) override;
    void addTriangle(float x1, float y1, float z1,
                     float x2, float y2, float z2,
                     float x3, float y3, float z3) override;
    void addTriangle(float* first, float* second, float* third) override;
    void addTriangle(const Vector3D& first, const Vector3D& second,
                     const Vector3D& third);
    void finalize() override;

    void setTransform(float* matrix) override;
    void setTransform(const Matrix3D& matrix);
    bool collision(CollisionModel3D* other, int accuracyDepth,
                   int maxProcessingTime, float* otherTransform) override;
    bool rayCollision(float* origin, float* direction, bool closest,
                      float segmentMinimum, float segmentMaximum) override;
    bool sphereCollision(float* origin, float radius) override;
    bool getCollidingTriangles(int& first, int& second) override;
    bool getCollidingTriangles(float* first, float* second,
                               bool modelSpace) override;
    bool getCollisionPoint(float* point, bool modelSpace) override;

    int getTriangleIndex(BoxedTriangle* triangle);

    std::vector<BoxedTriangle> m_Triangles;
    BoxTreeInnerNode m_Root;
    Matrix3D m_Transform;
    Matrix3D m_InvTransform;
    Triangle m_ColTri1;
    Triangle m_ColTri2;
    int m_iColTri1;
    int m_iColTri2;
    Vector3D m_ColPoint;
    enum CollisionType { Models, Ray, Sphere } m_ColType;
    bool m_Final;
    bool m_Static;
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(CollisionModel3D) == 4, "PDB CollisionModel3D layout");
static_assert(sizeof(std::vector<BoxedTriangle>) == 12,
              "PDB x86 std::vector<BoxedTriangle> layout");
static_assert(sizeof(CollisionModel3DImpl) == 340,
              "PDB CollisionModel3DImpl layout");
#endif
