#include "recovered_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

template <typename T>
T Max(T a, T b);

template <typename T>
T Min(T a, T b);

namespace {
constexpr float kGeometryEpsilon = 1.0e-8f;
constexpr float kInfiniteSegment = 2.9999999e30f;

Vector3D Absolute(const Vector3D& value) {
    return Vector3D(flabs(value.x), flabs(value.y), flabs(value.z));
}

Vector3D ComponentMin(const Vector3D& a, const Vector3D& b) {
    return Vector3D(Min<float>(a.x, b.x), Min<float>(a.y, b.y),
                    Min<float>(a.z, b.z));
}

Vector3D ComponentMax(const Vector3D& a, const Vector3D& b) {
    return Vector3D(Max<float>(a.x, b.x), Max<float>(a.y, b.y),
                    Max<float>(a.z, b.z));
}

Vector3D BoxHigh(const Box& box) {
    return box.getPosition() + box.getSize();
}

float Dot(const Vector3D& a, const Vector3D& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

struct Point2 {
    float x;
    float y;
};

Point2 Project2(const float* point, int dropAxis) {
    if (dropAxis == 0) return {point[1], point[2]};
    if (dropAxis == 1) return {point[0], point[2]};
    return {point[0], point[1]};
}

float Orient2(const Point2& a, const Point2& b, const Point2& c) {
    return (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
}

bool OnSegment2(const Point2& a, const Point2& b, const Point2& p) {
    return p.x >= Min<float>(a.x,b.x)-kGeometryEpsilon &&
           p.x <= Max<float>(a.x,b.x)+kGeometryEpsilon &&
           p.y >= Min<float>(a.y,b.y)-kGeometryEpsilon &&
           p.y <= Max<float>(a.y,b.y)+kGeometryEpsilon &&
           flabs(Orient2(a,b,p)) <= kGeometryEpsilon;
}

bool SegmentsIntersect2(const Point2& a, const Point2& b,
                        const Point2& c, const Point2& d) {
    const float abC = Orient2(a,b,c);
    const float abD = Orient2(a,b,d);
    const float cdA = Orient2(c,d,a);
    const float cdB = Orient2(c,d,b);
    if (((abC > kGeometryEpsilon && abD < -kGeometryEpsilon) ||
         (abC < -kGeometryEpsilon && abD > kGeometryEpsilon)) &&
        ((cdA > kGeometryEpsilon && cdB < -kGeometryEpsilon) ||
         (cdA < -kGeometryEpsilon && cdB > kGeometryEpsilon))) {
        return true;
    }
    return (flabs(abC) <= kGeometryEpsilon && OnSegment2(a,b,c)) ||
           (flabs(abD) <= kGeometryEpsilon && OnSegment2(a,b,d)) ||
           (flabs(cdA) <= kGeometryEpsilon && OnSegment2(c,d,a)) ||
           (flabs(cdB) <= kGeometryEpsilon && OnSegment2(c,d,b));
}

bool PointInTriangle2(const Point2& p, const Point2& a,
                      const Point2& b, const Point2& c) {
    const float area = Orient2(a,b,c);
    if (flabs(area) <= kGeometryEpsilon) return false;
    const float s1 = Orient2(a,b,p);
    const float s2 = Orient2(b,c,p);
    const float s3 = Orient2(c,a,p);
    return (s1 >= -kGeometryEpsilon && s2 >= -kGeometryEpsilon &&
            s3 >= -kGeometryEpsilon) ||
           (s1 <= kGeometryEpsilon && s2 <= kGeometryEpsilon &&
            s3 <= kGeometryEpsilon);
}

bool PointInTriangle3(const Vector3D& point, const Triangle& triangle) {
    Plane plane(triangle.v1, triangle.v2, triangle.v3);
    if (flabs(plane.Classify(point)) > 2.0e-5f) return false;
    TriangleDesc projected(triangle, plane);
    return projected.pointInTri(point);
}

bool SegmentHitsTriangle(const Vector3D& start, const Vector3D& end,
                         const Triangle& triangle, Vector3D* hit = nullptr) {
    const Vector3D delta = end - start;
    Plane plane(triangle.v1, triangle.v2, triangle.v3);
    const float denominator = plane.normal * delta;
    if (IsZero(denominator)) return false;
    const float parameter = -(plane.Classify(start)) / denominator;
    if (parameter < -kGeometryEpsilon || parameter > 1.0f+kGeometryEpsilon) {
        return false;
    }
    const Vector3D point = start + parameter * delta;
    if (!PointInTriangle3(point, triangle)) return false;
    if (hit) *hit = point;
    return true;
}

bool SeparatesOnAxis(const Vector3D& axis, const Vector3D& delta,
                     const Vector3D& aHalf, const Vector3D& bHalf,
                     const Vector3D axesB[3]) {
    const float axisLength2 = Dot(axis, axis);
    if (axisLength2 <= kGeometryEpsilon*kGeometryEpsilon) return false;
    const float radiusA = aHalf.x*flabs(axis.x) +
                         aHalf.y*flabs(axis.y) +
                         aHalf.z*flabs(axis.z);
    const float radiusB = bHalf.x*flabs(Dot(axesB[0],axis)) +
                         bHalf.y*flabs(Dot(axesB[1],axis)) +
                         bHalf.z*flabs(Dot(axesB[2],axis));
    return flabs(Dot(delta,axis)) > radiusA + radiusB;
}

int DominantAxis(const Vector3D& value) {
    const Vector3D absolute = Absolute(value);
    if (absolute.x > absolute.y && absolute.x > absolute.z) return 0;
    if (absolute.y > absolute.z) return 1;
    return 2;
}
} // namespace

template <typename T>
T Max(T a, T b) {
    return a > b ? a : b;
}

template <typename T>
T Min(T a, T b) {
    return a < b ? a : b;
}

template int Max<int>(int, int);
template unsigned int Max<unsigned int>(unsigned int, unsigned int);
template float Max<float>(float, float);
template float Min<float>(float, float);

Vector3D::Vector3D() {}

Vector3D::Vector3D(const Vector3D& value)
    : x(value.x), y(value.y), z(value.z) {}

Vector3D::Vector3D(float X, float Y, float Z) : x(X), y(Y), z(Z) {}

Vector3D& Vector3D::operator+=(const Vector3D& value) {
    x += value.x;
    y += value.y;
    z += value.z;
    return *this;
}

Vector3D& Vector3D::operator*=(float scalar) {
    x *= scalar;
    y *= scalar;
    z *= scalar;
    return *this;
}

Vector3D& Vector3D::operator/=(float scalar) {
    x /= scalar;
    y /= scalar;
    z /= scalar;
    return *this;
}

float& Vector3D::operator[](int index) {
    return (&x)[index];
}

float Vector3D::operator[](int index) const {
    return (&x)[index];
}

Vector3D Vector3D::operator-() const {
    return Vector3D(-x, -y, -z);
}

float Vector3D::SquareMagnitude() const {
    return x*x + y*y + z*z;
}

float Vector3D::Magnitude() const {
    return std::sqrt(SquareMagnitude());
}

Vector3D Vector3D::Normalized() const {
    const float length = Magnitude();
    return Vector3D(x/length, y/length, z/length);
}

Vector3D operator*(float scalar, const Vector3D& value) {
    return Vector3D(scalar*value.x, scalar*value.y, scalar*value.z);
}

float operator*(const Vector3D& left, const Vector3D& right) {
    return left.x*right.x + left.y*right.y + left.z*right.z;
}

Vector3D operator-(const Vector3D& left, const Vector3D& right) {
    return Vector3D(left.x-right.x, left.y-right.y, left.z-right.z);
}

Vector3D operator+(const Vector3D& left, const Vector3D& right) {
    return Vector3D(left.x+right.x, left.y+right.y, left.z+right.z);
}

Vector3D CrossProduct(const Vector3D& left, const Vector3D& right) {
    return Vector3D(left.y*right.z-left.z*right.y,
                    left.z*right.x-left.x*right.z,
                    left.x*right.y-left.y*right.x);
}

Vector3D Transform(const Vector3D& value, const Matrix3D& matrix) {
    return Vector3D(value.x*matrix.m[0][0] + value.y*matrix.m[1][0] +
                        value.z*matrix.m[2][0] + matrix.m[3][0],
                    value.x*matrix.m[0][1] + value.y*matrix.m[1][1] +
                        value.z*matrix.m[2][1] + matrix.m[3][1],
                    value.x*matrix.m[0][2] + value.y*matrix.m[1][2] +
                        value.z*matrix.m[2][2] + matrix.m[3][2]);
}

float DotWithCol(const Vector3D& value, const Matrix3& matrix, int column) {
    return value.x*matrix.m[0][column] + value.y*matrix.m[1][column] +
           value.z*matrix.m[2][column];
}

bool IsZero(float value) {
    return flabs(value) < kGeometryEpsilon;
}

float flabs(float value) {
    return value < 0.0f ? -value : value;
}

float& Matrix3::operator()(int row, int column) {
    return m[row][column];
}

float Matrix3::operator()(int row, int column) const {
    return m[row][column];
}

Vector3D& Matrix3::baseRow(int row) {
    return *reinterpret_cast<Vector3D*>(m[row]);
}

float& Matrix3D::operator()(int row, int column) {
    return m[row][column];
}

Plane::Plane(const Vector3D& a, const Vector3D& b, const Vector3D& c)
    : normal(CrossProduct(b-a, c-a).Normalized()), d(-(normal*a)) {}

float Plane::Classify(const Vector3D& point) {
    return normal*point + d;
}

Triangle::Triangle(const Vector3D& first, const Vector3D& second,
                   const Vector3D& third)
    : v1(first), v2(second), v3(third),
      center((1.0f/3.0f) * (first+second+third)) {}

Triangle::Triangle(const Triangle& other)
    : v1(other.v1), v2(other.v2), v3(other.v3), center(other.center) {}

Triangle::Triangle(Triangle&& other)
    : v1(other.v1), v2(other.v2), v3(other.v3), center(other.center) {}

bool Triangle::intersect(const Triangle& other) const {
    float a0[3] = {v1.x,v1.y,v1.z};
    float a1[3] = {v2.x,v2.y,v2.z};
    float a2[3] = {v3.x,v3.y,v3.z};
    float b0[3] = {other.v1.x,other.v1.y,other.v1.z};
    float b1[3] = {other.v2.x,other.v2.y,other.v2.z};
    float b2[3] = {other.v3.x,other.v3.y,other.v3.z};
    return tri_tri_intersect(a0,a1,a2,b0,b1,b2) != 0;
}

bool Triangle::intersect(const Vector3D& origin,
                         const Vector3D& direction,
                         Vector3D& hitPoint, float& hitDistance,
                         float segmentMaximum) const {
    Plane plane(v1,v2,v3);
    const float denominator = plane.normal*direction;
    if (IsZero(denominator)) return false;
    const float distance = -plane.Classify(origin)/denominator;
    if (distance <= 0.0f || distance > segmentMaximum) return false;
    const Vector3D candidate = origin + distance*direction;
    TriangleDesc projected(*this,plane);
    if (!projected.pointInTri(candidate)) return false;
    hitPoint = candidate;
    hitDistance = distance;
    return true;
}

bool Triangle::intersect(const Vector3D& sphereCenter, float radius,
                         Vector3D& closestPoint) const {
    Plane plane(v1,v2,v3);
    const float signedDistance = plane.Classify(sphereCenter);
    if (flabs(signedDistance) > radius) return false;
    const Vector3D projected = sphereCenter - signedDistance*plane.normal;
    TriangleDesc descriptor(*this,plane);
    if (!descriptor.pointInTri(projected)) return false;
    closestPoint = projected;
    return true;
}

TriangleDesc::TriangleDesc(const Triangle& triangle, const Plane& plane)
    : Triangle(triangle), i1(0), i2(1) {
    const Vector3D magnitude = Absolute(plane.normal);
    if (magnitude.x > magnitude.y) {
        if (magnitude.x > magnitude.z) {
            i1 = 1; i2 = 2;
        } else {
            i1 = 0; i2 = 2;
        }
    } else if (magnitude.y > magnitude.z) {
        i1 = 0; i2 = 2;
    } else {
        i1 = 0; i2 = 1;
    }
}

bool TriangleDesc::pointInTri(const Vector3D& point) {
    const float ax = v1[i1], ay = v1[i2];
    const float bx = v2[i1], by = v2[i2];
    const float cx = v3[i1], cy = v3[i2];
    const float px = point[i1], py = point[i2];
    const float denominator = (by-cy)*(ax-cx) + (cx-bx)*(ay-cy);
    if (flabs(denominator) <= kGeometryEpsilon) return false;
    const float a = ((by-cy)*(px-cx) + (cx-bx)*(py-cy))/denominator;
    const float b = ((cy-ay)*(px-cx) + (ax-cx)*(py-cy))/denominator;
    const float c = 1.0f-a-b;
    return a >= -kGeometryEpsilon && b >= -kGeometryEpsilon &&
           c >= -kGeometryEpsilon;
}

const Vector3D& TriangleDesc::operator[](int index) {
    if (index == 0 || index == 3) return v1;
    if (index == 2) return v3;
    return v2;
}

int coplanar_tri_tri(float* normal, float* v0, float* v1, float* v2,
                      float* u0, float* u1, float* u2) {
    const int dropAxis = DominantAxis(Vector3D(normal[0],normal[1],normal[2]));
    Point2 pv[3] = {Project2(v0,dropAxis),Project2(v1,dropAxis),
                    Project2(v2,dropAxis)};
    Point2 pu[3] = {Project2(u0,dropAxis),Project2(u1,dropAxis),
                    Project2(u2,dropAxis)};
    for (int i=0;i<3;++i) {
        for (int j=0;j<3;++j) {
            if (SegmentsIntersect2(pv[i],pv[(i+1)%3],
                                   pu[j],pu[(j+1)%3])) return 1;
        }
    }
    if (PointInTriangle2(pv[0],pu[0],pu[1],pu[2]) ||
        PointInTriangle2(pu[0],pv[0],pv[1],pv[2])) return 1;
    return 0;
}

int tri_tri_intersect(float* v0, float* v1, float* v2,
                      float* u0, float* u1, float* u2) {
    const Triangle first(Vector3D(v0[0],v0[1],v0[2]),
                         Vector3D(v1[0],v1[1],v1[2]),
                         Vector3D(v2[0],v2[1],v2[2]));
    const Triangle second(Vector3D(u0[0],u0[1],u0[2]),
                          Vector3D(u1[0],u1[1],u1[2]),
                          Vector3D(u2[0],u2[1],u2[2]));
    Plane firstPlane(first.v1,first.v2,first.v3);
    Plane secondPlane(second.v1,second.v2,second.v3);
    const float d0 = firstPlane.Classify(second.v1);
    const float d1 = firstPlane.Classify(second.v2);
    const float d2 = firstPlane.Classify(second.v3);
    if ((d0 > kGeometryEpsilon && d1 > kGeometryEpsilon &&
         d2 > kGeometryEpsilon) ||
        (d0 < -kGeometryEpsilon && d1 < -kGeometryEpsilon &&
         d2 < -kGeometryEpsilon)) return 0;
    const float e0 = secondPlane.Classify(first.v1);
    const float e1 = secondPlane.Classify(first.v2);
    const float e2 = secondPlane.Classify(first.v3);
    if ((e0 > kGeometryEpsilon && e1 > kGeometryEpsilon &&
         e2 > kGeometryEpsilon) ||
        (e0 < -kGeometryEpsilon && e1 < -kGeometryEpsilon &&
         e2 < -kGeometryEpsilon)) return 0;
    if (flabs(d0)+flabs(d1)+flabs(d2) <= 3.0f*kGeometryEpsilon) {
        float n[3] = {firstPlane.normal.x,firstPlane.normal.y,
                      firstPlane.normal.z};
        return coplanar_tri_tri(n,v0,v1,v2,u0,u1,u2);
    }
    const Vector3D firstVertices[3] = {first.v1,first.v2,first.v3};
    const Vector3D secondVertices[3] = {second.v1,second.v2,second.v3};
    for (int i=0;i<3;++i) {
        if (SegmentHitsTriangle(firstVertices[i],firstVertices[(i+1)%3],second))
            return 1;
        if (SegmentHitsTriangle(secondVertices[i],secondVertices[(i+1)%3],first))
            return 1;
    }
    return false;
}

Vector3D my_tri_tri_intersect(const Triangle& first,
                              const Triangle& second) {
    if (!first.intersect(second)) return Vector3D::Zero;
    Vector3D point;
    const Vector3D a[3] = {first.v1,first.v2,first.v3};
    const Vector3D b[3] = {second.v1,second.v2,second.v3};
    for (int i=0;i<3;++i) {
        if (SegmentHitsTriangle(a[i],a[(i+1)%3],second,&point)) return point;
        if (SegmentHitsTriangle(b[i],b[(i+1)%3],first,&point)) return point;
    }
    for (const Vector3D& vertex : a) {
        if (PointInTriangle3(vertex,second)) return vertex;
    }
    for (const Vector3D& vertex : b) {
        if (PointInTriangle3(vertex,first)) return vertex;
    }
    return 0.5f*(first.center + second.center);
}

RotationState::RotationState(const Matrix3D& transform) : t(transform) {
    for (int axis=0;axis<3;++axis) {
        N[axis] = Vector3D(transform(0,axis),transform(1,axis),
                           transform(2,axis));
    }
}

bool Box::intersect(const Vector3D& point) const {
    const Vector3D high = BoxHigh(*this);
    return point.x >= m_Pos.x && point.x <= high.x &&
           point.y >= m_Pos.y && point.y <= high.y &&
           point.z >= m_Pos.z && point.z <= high.z;
}

bool Box::intersect(const Box& other) {
    const Vector3D firstHigh = BoxHigh(*this);
    const Vector3D secondHigh = BoxHigh(other);
    return m_Pos.x <= secondHigh.x && other.m_Pos.x <= firstHigh.x &&
           m_Pos.y <= secondHigh.y && other.m_Pos.y <= firstHigh.y &&
           m_Pos.z <= secondHigh.z && other.m_Pos.z <= firstHigh.z;
}

bool Box::intersect(const Vector3D& origin,
                    const Vector3D& direction) {
    const Vector3D low = m_Pos;
    const Vector3D high = BoxHigh(*this);
    float minimum = 0.0f;
    float maximum = std::numeric_limits<float>::infinity();
    for (int axis=0;axis<3;++axis) {
        const float d = direction[axis];
        if (flabs(d) <= kGeometryEpsilon) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis])
                return false;
            continue;
        }
        float nearValue = (low[axis]-origin[axis])/d;
        float farValue = (high[axis]-origin[axis])/d;
        if (nearValue > farValue) std::swap(nearValue,farValue);
        minimum = Max<float>(minimum,nearValue);
        maximum = Min<float>(maximum,farValue);
        if (minimum > maximum) return false;
    }
    return true;
}

bool Box::intersect(const Vector3D& origin, const Vector3D& direction,
                    float segmentMaximum) {
    if (segmentMaximum > kInfiniteSegment)
        return intersect(origin,direction);
    const Vector3D halfDirection = (segmentMaximum*0.5f)*direction;
    const Vector3D segmentCenter = origin + halfDirection;
    const Vector3D relative = segmentCenter-m_Center;
    const Vector3D absoluteDirection = Absolute(halfDirection);
    const Vector3D extent = m_Size;
    for (int axis=0;axis<3;++axis) {
        if (flabs(relative[axis]) > extent[axis]+absoluteDirection[axis])
            return false;
    }
    const Vector3D cross = CrossProduct(relative,halfDirection);
    const int a[3] = {0,1,2};
    const int b[3] = {1,2,0};
    const int c[3] = {2,0,1};
    for (int i=0;i<3;++i) {
        const float left = flabs(cross[i]);
        const float right = extent[b[i]]*absoluteDirection[c[i]] +
                            extent[c[i]]*absoluteDirection[b[i]];
        if (left > right) return false;
    }
    return true;
}

bool Box::intersect(const Vector3D& origin, float radius) {
    float squareDistance = 0.0f;
    for (int axis=0;axis<3;++axis) {
        float excess = 0.0f;
        if (origin[axis] < m_Pos[axis]) excess = m_Pos[axis]-origin[axis];
        else if (origin[axis] > m_Pos[axis]+m_Size[axis])
            excess = origin[axis]-(m_Pos[axis]+m_Size[axis]);
        squareDistance += excess*excess;
    }
    return squareDistance <= radius*radius;
}

bool Box::intersect(const Box& other, RotationState& rotation) {
    const Vector3D axesA[3] = {Vector3D(1,0,0),Vector3D(0,1,0),
                               Vector3D(0,0,1)};
    Vector3D axesB[3] = {rotation.N[0].Normalized(),
                         rotation.N[1].Normalized(),
                         rotation.N[2].Normalized()};
    const Vector3D centerB = Transform(other.m_Center,rotation.t);
    const Vector3D delta = centerB-m_Center;
    const Vector3D aHalf = 0.5f*m_Size;
    const Vector3D bHalf = 0.5f*other.m_Size;
    for (const Vector3D& axis : axesA)
        if (SeparatesOnAxis(axis,delta,aHalf,bHalf,axesB)) return false;
    for (const Vector3D& axis : axesB)
        if (SeparatesOnAxis(axis,delta,aHalf,bHalf,axesB)) return false;
    for (const Vector3D& axisA : axesA) {
        for (const Vector3D& axisB : axesB) {
            if (SeparatesOnAxis(CrossProduct(axisA,axisB),delta,
                                aHalf,bHalf,axesB)) return false;
        }
    }
    return true;
}

const Vector3D& Box::getPosition() const { return m_Pos; }
const Vector3D& Box::getSize() const { return m_Size; }
const Vector3D& Box::getCenter() const { return m_Center; }

Box::Box() : m_Pos(), m_Size(), m_Center() {}

Box::Box(const Vector3D& position, const Vector3D& size)
    : m_Pos(position), m_Size(size), m_Center(position+0.5f*size) {}

Box::Box(const Box& other)
    : m_Pos(other.m_Pos), m_Size(other.m_Size), m_Center(other.m_Center) {}

Box::~Box() {}

BoxTreeNode::BoxTreeNode() : Box() {}

BoxTreeNode::BoxTreeNode(const Vector3D& position, const Vector3D& size)
    : Box(position,size) {}

BoxTreeNode::BoxTreeNode(const BoxTreeNode& other) : Box(other) {}

BoxTreeNode::BoxTreeNode(BoxTreeNode&& other) : Box(other) {}

BoxTreeNode::~BoxTreeNode() {}

BoxedTriangle::BoxedTriangle(const Vector3D& first,
                             const Vector3D& second,
                             const Vector3D& third)
    : BoxTreeNode(ComponentMin(first,ComponentMin(second,third)),
                  ComponentMax(first,ComponentMax(second,third))-
                      ComponentMin(first,ComponentMin(second,third))),
      Triangle(first,second,third) {}

BoxedTriangle::BoxedTriangle(const BoxedTriangle& other)
    : BoxTreeNode(other), Triangle(other) {}

BoxedTriangle::BoxedTriangle(BoxedTriangle&& other)
    : BoxTreeNode(std::move(other)), Triangle(std::move(other)) {}

BoxedTriangle::~BoxedTriangle() {}

bool BoxedTriangle::isLeaf() const { return true; }
int BoxedTriangle::getSonsNumber() { return 0; }
BoxTreeNode* BoxedTriangle::getSon(int which) {
    (void)which;
    return nullptr;
}
int BoxedTriangle::getTrianglesNumber() { return 1; }
BoxedTriangle* BoxedTriangle::getTriangle(int which) {
    return which == 0 ? this : nullptr;
}

BoxTreeInnerNode::BoxTreeInnerNode(const Vector3D& position,
                                   const Vector3D& size, int logDepth)
    : BoxTreeNode(position,size), m_First(nullptr), m_OwnFirst(true),
      m_Second(nullptr), m_OwnSecond(true), m_logdepth(logDepth), m_Boxes() {}

BoxTreeInnerNode::~BoxTreeInnerNode() {
    if (m_OwnFirst) delete m_First;
    if (m_OwnSecond) delete m_Second;
    m_First = nullptr;
    m_Second = nullptr;
}

bool BoxTreeInnerNode::isLeaf() const { return false; }

int BoxTreeInnerNode::createSons(const Vector3D& splitCenter) {
    if (m_First || m_Second) return 0;
    int axis = 0;
    if (m_Size.y > m_Size.x && m_Size.y >= m_Size.z) axis = 1;
    else if (m_Size.z > m_Size.x && m_Size.z > m_Size.y) axis = 2;
    const float low = m_Pos[axis];
    const float high = low+m_Size[axis];
    float split = splitCenter[axis];
    if (split <= low+kGeometryEpsilon || split >= high-kGeometryEpsilon)
        split = (low+high)*0.5f;
    if (split <= low+kGeometryEpsilon || split >= high-kGeometryEpsilon)
        return 0;

    Vector3D firstSize = m_Size;
    Vector3D secondSize = m_Size;
    firstSize[axis] = split-low;
    secondSize[axis] = high-split;
    Vector3D secondPosition = m_Pos;
    secondPosition[axis] = split;
    BoxTreeInnerNode* first =
        new BoxTreeInnerNode(m_Pos,firstSize,m_logdepth+1);
    BoxTreeInnerNode* second =
        new BoxTreeInnerNode(secondPosition,secondSize,m_logdepth+1);
    m_First = first;
    m_Second = second;
    m_OwnFirst = true;
    m_OwnSecond = true;
    return 1;
}

void BoxTreeInnerNode::recalcBounds(Vector3D& center) {
    if (m_Boxes.empty()) {
        if (m_First && m_Second) {
            const Vector3D low = ComponentMin(m_First->getPosition(),
                                              m_Second->getPosition());
            const Vector3D high = ComponentMax(BoxHigh(*m_First),
                                               BoxHigh(*m_Second));
            m_Pos = low;
            m_Size = high-low;
            m_Center = low+0.5f*m_Size;
        }
        center = m_Center;
        return;
    }
    Vector3D low = m_Boxes.front()->getPosition();
    Vector3D high = BoxHigh(*m_Boxes.front());
    for (BoxedTriangle* triangle : m_Boxes) {
        low = ComponentMin(low,triangle->getPosition());
        high = ComponentMax(high,BoxHigh(*triangle));
    }
    m_Pos = low;
    m_Size = high-low;
    m_Center = low+0.5f*m_Size;
    center = m_Center;
}

int BoxTreeInnerNode::divide(int depth) {
    if (depth <= 0 || m_Boxes.size() < 2) return 0;
    Vector3D splitCenter;
    recalcBounds(splitCenter);
    if (!createSons(splitCenter)) return 0;
    auto* first = static_cast<BoxTreeInnerNode*>(m_First);
    auto* second = static_cast<BoxTreeInnerNode*>(m_Second);
    std::vector<BoxedTriangle*> left;
    std::vector<BoxedTriangle*> right;
    std::vector<BoxedTriangle*> crossing;
    left.reserve(m_Boxes.size());
    right.reserve(m_Boxes.size());
    crossing.reserve(m_Boxes.size());
    for (BoxedTriangle* triangle : m_Boxes) {
        const bool inFirst = first->intersect(*triangle);
        const bool inSecond = second->intersect(*triangle);
        if (inFirst) left.push_back(triangle);
        if (inSecond) right.push_back(triangle);
        if (!inFirst && !inSecond) crossing.push_back(triangle);
    }
    if (left.size() == m_Boxes.size() && right.size() == m_Boxes.size()) {
        delete m_First;
        delete m_Second;
        m_First = m_Second = nullptr;
        m_OwnFirst = m_OwnSecond = true;
        return 0;
    }
    first->m_Boxes.swap(left);
    second->m_Boxes.swap(right);
    m_Boxes.swap(crossing);
    first->divide(depth-1);
    second->divide(depth-1);
    return 1;
}

int BoxTreeInnerNode::getSonsNumber() {
    return (m_First ? 1 : 0) + (m_Second ? 1 : 0);
}

int BoxTreeInnerNode::getTrianglesNumber() {
    return static_cast<int>(m_Boxes.size());
}

BoxedTriangle* BoxTreeInnerNode::getTriangle(int which) {
    if (which < 0 || static_cast<std::size_t>(which) >= m_Boxes.size())
        return nullptr;
    return m_Boxes[static_cast<std::size_t>(which)];
}

BoxTreeNode* BoxTreeInnerNode::getSon(int which) {
    if (which == 0) return m_First;
    if (which == 1) return m_Second;
    return nullptr;
}
