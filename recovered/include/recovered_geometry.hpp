#pragma once

#include "recovered_math3d.hpp"

#include <vector>

template <typename T>
T Max(T left, T right);

// PDB layouts for box.obj / box_bld.obj.  These declarations keep the
// original 32-bit member ordering while exposing the recovered geometry API.
class Box {
public:
    Box();
    Box(const Vector3D& position, const Vector3D& size);
    Box(const Box& other);
    virtual ~Box();

    bool intersect(const Vector3D& point) const;
    bool intersect(const Box& other);
    bool intersect(const Vector3D& origin, const Vector3D& direction);
    bool intersect(const Vector3D& origin, const Vector3D& direction,
                   float segmentMaximum);
    bool intersect(const Vector3D& origin, float radius);
    bool intersect(const Box& other, struct RotationState& rotation);
    float getVolume() const;

    const Vector3D& getPosition() const;
    const Vector3D& getSize() const;
    const Vector3D& getCenter() const;

protected:
    Vector3D m_Pos;
    Vector3D m_Size;
    Vector3D m_Center;
};

struct RotationState {
    Vector3D N[3];
    Matrix3D t;

    explicit RotationState(const Matrix3D& transform);
};

struct Triangle {
    Vector3D v1;
    Vector3D v2;
    Vector3D v3;
    Vector3D center;

    Triangle(const Vector3D& first, const Vector3D& second,
             const Vector3D& third);
    Triangle(const Triangle& other);
    Triangle(Triangle&& other);
    Triangle& operator=(const Triangle& other) = default;
    bool intersect(const Triangle& other) const;
    bool intersect(const Vector3D& origin, const Vector3D& direction,
                   Vector3D& hitPoint, float& hitDistance,
                   float segmentMaximum) const;
    bool intersect(const Vector3D& center, float radius,
                   Vector3D& closestPoint) const;
};

struct Plane {
    Vector3D normal;
    float d;

    Plane(const Vector3D& a, const Vector3D& b, const Vector3D& c);
    float Classify(const Vector3D& point);
};

struct TriangleDesc : Triangle {
    int i1;
    int i2;

    TriangleDesc(const Triangle& triangle, const Plane& plane);
    bool pointInTri(const Vector3D& point);
    const Vector3D& operator[](int index);
};

class BoxTreeNode : public Box {
public:
    BoxTreeNode();
    BoxTreeNode(const Vector3D& position, const Vector3D& size);
    BoxTreeNode(const BoxTreeNode& other);
    BoxTreeNode(BoxTreeNode&& other);
    virtual ~BoxTreeNode();

    virtual bool isLeaf() const = 0;
    virtual int getSonsNumber() = 0;
    virtual BoxTreeNode* getSon(int which) = 0;
    virtual int getTrianglesNumber() = 0;
    virtual class BoxedTriangle* getTriangle(int which) = 0;
};

class BoxedTriangle : public BoxTreeNode, public Triangle {
public:
    BoxedTriangle(const Vector3D& first, const Vector3D& second,
                  const Vector3D& third);
    BoxedTriangle(const BoxedTriangle& other);
    BoxedTriangle(BoxedTriangle&& other);
    ~BoxedTriangle() override;

    bool isLeaf() const override;
    int getSonsNumber() override;
    BoxTreeNode* getSon(int which) override;
    int getTrianglesNumber() override;
    BoxedTriangle* getTriangle(int which) override;
};

class BoxTreeInnerNode : public BoxTreeNode {
public:
    BoxTreeInnerNode(const Vector3D& position, const Vector3D& size,
                     int logDepth);
    ~BoxTreeInnerNode() override;

    bool isLeaf() const override;
    int createSons(const Vector3D& splitCenter);
    void recalcBounds(Vector3D& center);
    int divide(int depth);
    int getSonsNumber() override;
    int getTrianglesNumber() override;
    BoxedTriangle* getTriangle(int which) override;
    BoxTreeNode* getSon(int which) override;

    BoxTreeNode* m_First;
    bool m_OwnFirst;
    BoxTreeNode* m_Second;
    bool m_OwnSecond;
    int m_logdepth;
    std::vector<BoxedTriangle*> m_Boxes;
};

int coplanar_tri_tri(float* normal, float* v0, float* v1, float* v2,
                     float* u0, float* u1, float* u2);
int tri_tri_intersect(float* v0, float* v1, float* v2,
                      float* u0, float* u1, float* u2);
Vector3D my_tri_tri_intersect(const Triangle& first,
                              const Triangle& second);

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(Vector3D) == 12, "PDB Vector3D layout");
static_assert(sizeof(Matrix3) == 36, "PDB Matrix3 layout");
static_assert(sizeof(Matrix3D) == 64, "PDB Matrix3D layout");
static_assert(sizeof(Box) == 40, "PDB Box layout");
static_assert(sizeof(RotationState) == 100, "PDB RotationState layout");
static_assert(sizeof(Triangle) == 48, "PDB Triangle layout");
static_assert(sizeof(TriangleDesc) == 56, "PDB TriangleDesc layout");
static_assert(sizeof(BoxTreeNode) == 40, "PDB BoxTreeNode layout");
static_assert(sizeof(BoxedTriangle) == 88, "PDB BoxedTriangle layout");
static_assert(sizeof(BoxTreeInnerNode) == 72, "PDB BoxTreeInnerNode layout");
#endif
