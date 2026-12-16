//==============================================================================================================================================================================
/// \file
/// \brief     Math
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lMath.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <utility>
/// \endcond

using namespace Lumen;

const Math::Vector2 Math::Vector2::cZero { 0.f, 0.f };
const Math::Vector2 Math::Vector2::cOne { 1.f, 1.f };
const Math::Vector3 Math::Vector3::cZero { 0.f, 0.f, 0.f };
const Math::Vector3 Math::Vector3::cOne { 1.f, 1.f, 1.f };
const Math::Vector4 Math::Vector4::cZero { 0.f, 0.f, 0.f, 0.f };
const Math::Vector4 Math::Vector4::cOne { 1.f, 1.f, 1.f, 1.f };

const Math::Matrix22 Math::Matrix22::cIdentity { 1.f, 0.f,
                                                 0.f, 1.f };
const Math::Matrix33 Math::Matrix33::cIdentity { 1.f, 0.f, 0.f,
                                                 0.f, 1.f, 0.f,
                                                 0.f, 0.f, 1.f };
const Math::Matrix44 Math::Matrix44::cIdentity { 1.f, 0.f, 0.f, 0.f,
                                                 0.f, 1.f, 0.f, 0.f,
                                                 0.f, 0.f, 1.f, 0.f,
                                                 0.f, 0.f, 0.f, 1.f };

const Math::Quaternion Math::Quaternion::cIdentity { 0.f, 0.f, 0.f, 1.f };

/// length
float Math::Vector2::Length() const noexcept
{
    return std::sqrt(LengthSquared());
}

/// make the length one, false when the vector has no length, it is left as it is then
bool Math::Vector2::Normalize() noexcept
{
    const float length = Length();
    if (length <= EPSILON)
    {
        return false;
    }
    *this /= length;
    return true;
}

/// length
float Math::Vector3::Length() const noexcept
{
    return std::sqrt(LengthSquared());
}

/// make the length one, false when the vector has no length, it is left as it is then
bool Math::Vector3::Normalize() noexcept
{
    const float length = Length();
    if (length <= EPSILON)
    {
        return false;
    }
    *this /= length;
    return true;
}

/// length
float Math::Vector4::Length() const noexcept
{
    return std::sqrt(LengthSquared());
}

/// make the length one, false when the vector has no length, it is left as it is then
bool Math::Vector4::Normalize() noexcept
{
    const float length = Length();
    if (length <= EPSILON)
    {
        return false;
    }
    *this /= length;
    return true;
}

/// determinant
float Math::Matrix33::Determinant() const noexcept
{
    return Row(0).Dot(Row(1).Cross(Row(2)));
}

/// inverse, false when the matrix has none, its rows are flat, the result is left as it is then
bool Math::Matrix33::Inverse(Math::Matrix33 &result) const noexcept
{
    // the columns of the inverse are the cross products of the other two rows, over the determinant
    const Vector3 c0 = Row(1).Cross(Row(2));
    const Vector3 c1 = Row(2).Cross(Row(0));
    const Vector3 c2 = Row(0).Cross(Row(1));
    const float determinant = Row(0).Dot(c0);
    if (std::abs(determinant) < 1e-12f)
    {
        return false;
    }
    const float scale = 1.f / determinant;
    result = Matrix33(c0.x * scale, c1.x * scale, c2.x * scale,
                      c0.y * scale, c1.y * scale, c2.y * scale,
                      c0.z * scale, c1.z * scale, c2.z * scale);
    return true;
}

/// a row vector times a matrix, the rows of the matrix summed by the components of the vector
Math::Vector3 Math::operator*(const Math::Vector3 &v, const Math::Matrix33 &m) noexcept
{
    return m.Row(0) * v.x + m.Row(1) * v.y + m.Row(2) * v.z;
}

/// translation matrix
Math::Matrix44 Math::Matrix44::Translation(const Math::Vector3 &position) noexcept
{
    Matrix44 result;
    result._11 = 1.f; result._12 = 0.f; result._13 = 0.f; result._14 = 0.f;
    result._21 = 0.f; result._22 = 1.f; result._23 = 0.f; result._24 = 0.f;
    result._31 = 0.f; result._32 = 0.f; result._33 = 1.f; result._34 = 0.f;
    result._41 = position.x; result._42 = position.y; result._43 = position.z; result._44 = 1.f;
    return result;
}

/// scale matrix
Math::Matrix44 Math::Matrix44::Scale(const Math::Vector3 &scale) noexcept
{
    Matrix44 result;
    result._11 = scale.x; result._12 = 0.f;     result._13 = 0.f;     result._14 = 0.f;
    result._21 = 0.f;     result._22 = scale.y; result._23 = 0.f;     result._24 = 0.f;
    result._31 = 0.f;     result._32 = 0.f;     result._33 = scale.z; result._34 = 0.f;
    result._41 = 0.f;     result._42 = 0.f;     result._43 = 0.f;     result._44 = 1.f;
    return result;
}

/// from quaternion
Math::Matrix44 Math::Matrix44::FromQuaternion(const Math::Quaternion &quat) noexcept
{
    Matrix44 result;

    const float xx = quat.x * quat.x;
    const float yy = quat.y * quat.y;
    const float zz = quat.z * quat.z;
    const float xy = quat.x * quat.y;
    const float xz = quat.x * quat.z;
    const float yz = quat.y * quat.z;
    const float wx = quat.w * quat.x;
    const float wy = quat.w * quat.y;
    const float wz = quat.w * quat.z;

    result._11 = 1.f - 2.f * (yy + zz);
    result._12 = 2.f * (xy + wz);
    result._13 = 2.f * (xz - wy);
    result._14 = 0.f;

    result._21 = 2.f * (xy - wz);
    result._22 = 1.f - 2.f * (xx + zz);
    result._23 = 2.f * (yz + wx);
    result._24 = 0.f;

    result._31 = 2.f * (xz + wy);
    result._32 = 2.f * (yz - wx);
    result._33 = 1.f - 2.f * (xx + yy);
    result._34 = 0.f;

    result._41 = 0.f;
    result._42 = 0.f;
    result._43 = 0.f;
    result._44 = 1.f;

    return result;
}

/// matrix multiplication
Math::Matrix44 Math::operator*(const Math::Matrix44 &m1, const Math::Matrix44 &m2) noexcept
{
    Matrix44 result = {};

    for (int row = 0; row < 4; ++row)
    {
        for (int col = 0; col < 4; ++col)
        {
            result.m[row][col] =
                m1.m[row][0] * m2.m[0][col] +
                m1.m[row][1] * m2.m[1][col] +
                m1.m[row][2] * m2.m[2][col] +
                m1.m[row][3] * m2.m[3][col];
        }
    }

    return result;
}

/// from yaw pitch and roll, yaw about the y-axis, pitch about the x-axis, roll about the z-axis, in degrees
Math::Quaternion Math::Quaternion::FromYawPitchRoll(float yaw, float pitch, float roll) noexcept
{
    // Half angles
    float cy = std::cos(ToRadians(yaw * 0.5f));
    float sy = std::sin(ToRadians(yaw * 0.5f));
    float cp = std::cos(ToRadians(pitch * 0.5f));
    float sp = std::sin(ToRadians(pitch * 0.5f));
    float cr = std::cos(ToRadians(roll * 0.5f));
    float sr = std::sin(ToRadians(roll * 0.5f));

    // Y up: yaw about the y-axis, pitch about the x-axis, roll about the z-axis
    Math::Quaternion q;
    q.w = cy * cp * cr + sy * sp * sr;
    q.x = cy * sp * cr + sy * cp * sr;
    q.y = sy * cp * cr - cy * sp * sr;
    q.z = cy * cp * sr - sy * sp * cr;
    return q;
}

/// quaternion from a matrix's first three rows (turned axes, inverse of Matrix44::FromQuaternion), rows must be unit and perpendicular, scale/shear makes it non-rotational
Math::Quaternion Math::Quaternion::FromRotationMatrix(const Math::Matrix44 &M) noexcept
{
    // the rotation as columns, r(row, column) = M(column, row), and the largest of w, x, y and z found first so it is not divided by a small one
    const auto r = [&M](int row, int column) { return M.m[column][row]; };
    const float trace = r(0, 0) + r(1, 1) + r(2, 2);
    Quaternion q;
    if (trace > 0.f)
    {
        const float s = 0.5f / std::sqrt(trace + 1.f);
        q.w = 0.25f / s;
        q.x = (r(2, 1) - r(1, 2)) * s;
        q.y = (r(0, 2) - r(2, 0)) * s;
        q.z = (r(1, 0) - r(0, 1)) * s;
    }
    else if ((r(0, 0) > r(1, 1)) && (r(0, 0) > r(2, 2)))
    {
        const float s = 2.f * std::sqrt((std::max)(1.f + r(0, 0) - r(1, 1) - r(2, 2), EPSILON));
        q.w = (r(2, 1) - r(1, 2)) / s;
        q.x = 0.25f * s;
        q.y = (r(0, 1) + r(1, 0)) / s;
        q.z = (r(0, 2) + r(2, 0)) / s;
    }
    else if (r(1, 1) > r(2, 2))
    {
        const float s = 2.f * std::sqrt((std::max)(1.f + r(1, 1) - r(0, 0) - r(2, 2), EPSILON));
        q.w = (r(0, 2) - r(2, 0)) / s;
        q.x = (r(0, 1) + r(1, 0)) / s;
        q.y = 0.25f * s;
        q.z = (r(1, 2) + r(2, 1)) / s;
    }
    else
    {
        const float s = 2.f * std::sqrt((std::max)(1.f + r(2, 2) - r(0, 0) - r(1, 1), EPSILON));
        q.w = (r(1, 0) - r(0, 1)) / s;
        q.x = (r(0, 2) + r(2, 0)) / s;
        q.y = (r(1, 2) + r(2, 1)) / s;
        q.z = 0.25f * s;
    }
    return q;
}

/// rotation about an axis by an angle in radians, the axis needs no unit length, a zero axis gives the identity
Math::Quaternion Math::Quaternion::FromAxisAngle(const Math::Vector3 &axis, float angle) noexcept
{
    const float length = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    if (length <= EPSILON)
    {
        return cIdentity;
    }
    const float s = std::sin(angle * 0.5f) / length;
    return Quaternion(axis.x * s, axis.y * s, axis.z * s, std::cos(angle * 0.5f));
}

/// conjugate, the opposite rotation of a unit quaternion
void Math::Quaternion::Conjugate() noexcept
{
    x = -x;
    y = -y;
    z = -z;
}

/// inverse, the conjugate divided by the squared length, the identity for a zero quaternion
void Math::Quaternion::Inverse(Math::Quaternion &result) const noexcept
{
    const float lengthSquared = x * x + y * y + z * z + w * w;
    if (lengthSquared <= 0.f)
    {
        result = cIdentity;
        return;
    }
    result = Quaternion(-x / lengthSquared, -y / lengthSquared, -z / lengthSquared, w / lengthSquared);
}

/// length of the quaternion
float Math::Quaternion::Length() const noexcept
{
    return std::sqrt(x * x + y * y + z * z + w * w);
}

/// make the quaternion have a unit length, the identity for a zero quaternion
void Math::Quaternion::Normalize() noexcept
{
    const float len = Length();
    if (len > EPSILON)
    {
        const float invLen = 1.f / len;
        x *= invLen;
        y *= invLen;
        z *= invLen;
        w *= invLen;
    }
    else
    {
        // zero length quaternion, set to identity
        x = 0.f;
        y = 0.f;
        z = 0.f;
        w = 1.f;
    }
}

/// euler angles in degrees about the x-axis (pitch), the y-axis (yaw) and the z-axis (roll), FromYawPitchRoll(y, x, z) gives the rotation back
Math::Vector3 Math::Quaternion::ToEulerAngles() const noexcept
{
    // the terms of the rotation matrix that hold the angles
    const float xx = x * x;
    const float yy = y * y;
    const float zz = z * z;
    const float m31 = 2.f * x * z + 2.f * y * w;
    const float m32 = 2.f * y * z - 2.f * x * w;
    const float m33 = 1.f - 2.f * xx - 2.f * yy;
    const float cosPitch = std::sqrt(m33 * m33 + m31 * m31);
    const float pitch = std::atan2(-m32, cosPitch);
    if (cosPitch > 1e-6f)
    {
        const float m12 = 2.f * x * y + 2.f * z * w;
        const float m22 = 1.f - 2.f * xx - 2.f * zz;
        return Vector3(ToDegrees(pitch), ToDegrees(std::atan2(m31, m33)), ToDegrees(std::atan2(m12, m22)));
    }

    // straight up or down, yaw and roll turn about the same axis, the roll takes both
    const float m11 = 1.f - 2.f * yy - 2.f * zz;
    const float m21 = 2.f * x * y - 2.f * z * w;
    return Vector3(ToDegrees(pitch), 0.f, ToDegrees(std::atan2(-m21, m11)));
}

/// a quaternion times a quaternion, the rotation of the second followed by the first, the quaternions need unit length
Math::Quaternion Math::operator*(const Math::Quaternion &q1, const Math::Quaternion &q2) noexcept
{
    Math::Quaternion result;
    result.w = q1.w * q2.w - q1.x * q2.x - q1.y * q2.y - q1.z * q2.z;
    result.x = q1.w * q2.x + q1.x * q2.w + q1.y * q2.z - q1.z * q2.y;
    result.y = q1.w * q2.y - q1.x * q2.z + q1.y * q2.w + q1.z * q2.x;
    result.z = q1.w * q2.z + q1.x * q2.y - q1.y * q2.x + q1.z * q2.w;
    return result;
}

/// a vector turned by the rotation, the quaternion needs a unit length
Math::Vector3 Math::Quaternion::Rotate(const Math::Vector3 &vector) const noexcept
{
    const Vector3 axis(x, y, z);
    const Vector3 t = axis.Cross(vector) * 2.f;
    return vector + t * w + axis.Cross(t);
}

/// distance along the ray where it meets a plane through a point, false when the ray is parallel to the plane or the plane is behind its origin
bool Math::Ray::IntersectPlane(const Math::Vector3 &point, const Math::Vector3 &normal, float &distance) const noexcept
{
    const float denominator = mDirection.Dot(normal);
    if (std::abs(denominator) < 1e-6f * std::sqrt(mDirection.LengthSquared() * normal.LengthSquared()))
    {
        return false;
    }
    const float along = (point - mOrigin).Dot(normal) / denominator;
    if (along <= 0.f)
    {
        return false;
    }
    distance = along;
    return true;
}

/// distance along the ray where it enters a box, by the slabs of its three axes
bool Math::Ray::IntersectBounds(const Math::Bounds &bounds, float &distance) const noexcept
{
    if (bounds.IsEmpty())
    {
        return false;
    }
    float enter = 0.f;
    float leave = (std::numeric_limits<float>::max)();
    const float origin[3] = { mOrigin.x, mOrigin.y, mOrigin.z };
    const float direction[3] = { mDirection.x, mDirection.y, mDirection.z };
    const float minimum[3] = { bounds.mMin.x, bounds.mMin.y, bounds.mMin.z };
    const float maximum[3] = { bounds.mMax.x, bounds.mMax.y, bounds.mMax.z };
    for (size_t axis = 0; axis < 3; axis++)
    {
        // a ray parallel to the slab is in it or never
        if (std::abs(direction[axis]) < (std::numeric_limits<float>::min)())
        {
            if ((origin[axis] < minimum[axis]) || (origin[axis] > maximum[axis]))
            {
                return false;
            }
            continue;
        }
        float slabNear = (minimum[axis] - origin[axis]) / direction[axis];
        float slabFar = (maximum[axis] - origin[axis]) / direction[axis];
        if (slabNear > slabFar)
        {
            std::swap(slabNear, slabFar);
        }
        enter = (std::max)(enter, slabNear);
        leave = (std::min)(leave, slabFar);
        if (enter > leave)
        {
            return false;
        }
    }
    distance = enter;
    return true;
}

/// distance along the ray where it meets a triangle, Moeller and Trumbore: the point as the barycentric coordinates of the triangle
bool Math::Ray::IntersectTriangle(const Math::Vector3 &a, const Math::Vector3 &b, const Math::Vector3 &c, float &distance) const noexcept
{
    const Math::Vector3 edge1 = b - a;
    const Math::Vector3 edge2 = c - a;
    const Math::Vector3 p = mDirection.Cross(edge2);
    const float determinant = edge1.Dot(p);
    if (std::abs(determinant) <= (std::numeric_limits<float>::min)())
    {
        return false;
    }
    const float inverse = 1.f / determinant;
    const Math::Vector3 t = mOrigin - a;
    const float u = t.Dot(p) * inverse;
    if ((u < 0.f) || (u > 1.f))
    {
        return false;
    }
    const Math::Vector3 q = t.Cross(edge1);
    const float v = mDirection.Dot(q) * inverse;
    if ((v < 0.f) || (u + v > 1.f))
    {
        return false;
    }
    const float along = edge2.Dot(q) * inverse;
    if (along <= 0.f)
    {
        return false;
    }
    distance = along;
    return true;
}
