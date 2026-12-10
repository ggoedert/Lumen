//==============================================================================================================================================================================
/// \file
/// \brief     Math interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"

/// \cond
#include <algorithm>
#include <type_traits>
#include <cstring>
#include <limits>
/// \endcond

/// Lumen Math namespace
namespace Lumen::Math
{
    struct Int2;
    struct Int3;
    struct Int4;
    struct Float2;
    struct Float3;
    struct Float4;
    struct Vector2;
    struct Vector3;
    struct Vector4;
    struct Matrix22;
    struct Matrix33;
    struct Matrix44;
    struct Quaternion;

    /// SIMD Vector
#if defined(SIMDSSE2)
    using SIMDVECTOR = __m128;
#elif defined(SIMDNEON)
    using SIMDVECTOR = float32x4_t;
#else
    struct SIMDVECTOR
    {
        union
        {
            float    mFVector4[4];
            uint32_t mUIVector4[4];
        };
    };
#endif

    constexpr float PI = 3.14159265358979323846f;
    constexpr float EPSILON = std::numeric_limits<float>::epsilon();

    constexpr float ToRadians(float degrees) noexcept { return degrees * (PI / 180.f); }
    constexpr float ToDegrees(float radians) noexcept { return radians * (180.f / PI); }

    /// SIMD Vector with 16-byte alignment
    struct alignas(16) Vector
    {
        inline operator SIMDVECTOR() const noexcept { return mV; }
        inline operator const float *() const noexcept { return mF; }

        union
        {
            float mF[4];
            SIMDVECTOR mV;
        };
    };

    /// 2D vector with int components
    struct Int2
    {
        Int2() = default;

        Int2(const Int2 &) = default;
        Int2 &operator=(const Int2 &) = default;

        Int2(Int2 &&) = default;
        Int2 &operator=(Int2 &&) = default;

        constexpr Int2(int _x, int _y) noexcept : x(_x), y(_y) {}
        explicit Int2(_In_reads_(2) const int *pArray) noexcept : x(pArray[0]), y(pArray[1]) {}

        bool operator==(const Int2 &o) const { return x == o.x && y == o.y; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, int, int>);
            return T { x, y };
        }

        int x, y;
    };

    /// 3D vector with int components
    struct Int3
    {
        Int3() = default;

        Int3(const Int3 &) = default;
        Int3 &operator=(const Int3 &) = default;

        Int3(Int3 &&) = default;
        Int3 &operator=(Int3 &&) = default;

        constexpr Int3(int _x, int _y, int _z) noexcept : x(_x), y(_y), z(_z) {}
        explicit Int3(_In_reads_(3) const int *pArray) noexcept : x(pArray[0]), y(pArray[1]), z(pArray[2]) {}

        bool operator==(const Int3 &o) const { return x == o.x && y == o.y && z == o.z; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, int, int, int>);
            return T { x, y, z };
        }

        int x, y, z;
    };

    /// 4D vector with int components
    struct Int4
    {
        Int4() = default;

        Int4(const Int4 &) = default;
        Int4 &operator=(const Int4 &) = default;

        Int4(Int4 &&) = default;
        Int4 &operator=(Int4 &&) = default;

        constexpr Int4(int _x, int _y, int _z, int _w) noexcept : x(_x), y(_y), z(_z), w(_w) {}
        explicit Int4(_In_reads_(4) const int *pArray) noexcept : x(pArray[0]), y(pArray[1]), z(pArray[2]), w(pArray[3]) {}

        bool operator==(const Int4 &o) const { return x == o.x && y == o.y && z == o.z && w == o.w; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, int, int, int, int>);
            return T { x, y, z, w };
        }

        int x, y, z, w;
    };

    /// 2D vector with float components
    struct Float2
    {
        Float2() = default;

        Float2(const Float2 &) = default;
        Float2 &operator=(const Float2 &) = default;

        Float2(Float2 &&) = default;
        Float2 &operator=(Float2 &&) = default;

        constexpr Float2(float _x, float _y) noexcept : x(_x), y(_y) {}
        explicit Float2(_In_reads_(2) const float *pArray) noexcept : x(pArray[0]), y(pArray[1]) {}

        bool operator==(const Float2 &o) const { return x == o.x && y == o.y; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, float, float>);
            return T { x, y };
        }

        float x, y;
    };

    /// 3D vector with float components
    struct Float3
    {
        Float3() = default;

        Float3(const Float3 &) = default;
        Float3 &operator=(const Float3 &) = default;

        Float3(Float3 &&) = default;
        Float3 &operator=(Float3 &&) = default;

        constexpr Float3(float _x, float _y, float _z) noexcept : x(_x), y(_y), z(_z) {}
        explicit Float3(_In_reads_(3) const float *pArray) noexcept : x(pArray[0]), y(pArray[1]), z(pArray[2]) {}

        bool operator==(const Float3 &o) const { return x == o.x && y == o.y && z == o.z; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, float, float, float>);
            return T { x, y, z };
        }

        float x, y, z;
    };

    /// 4D vector with float components
    struct Float4
    {
        Float4() = default;

        Float4(const Float4 &) = default;
        Float4 &operator=(const Float4 &) = default;

        Float4(Float4 &&) = default;
        Float4 &operator=(Float4 &&) = default;

        constexpr Float4(float _x, float _y, float _z, float _w) noexcept : x(_x), y(_y), z(_z), w(_w) {}
        explicit Float4(_In_reads_(4) const float *pArray) noexcept : x(pArray[0]), y(pArray[1]), z(pArray[2]), w(pArray[3]) {}

        bool operator==(const Float4 &o) const { return x == o.x && y == o.y && z == o.z && w == o.w; }

        template<typename T>
        operator T() const
        {
            static_assert(std::is_aggregate_v<T> || std::is_constructible_v<T, float, float, float, float>);
            return T { x, y, z, w };
        }

        float x, y, z, w;
    };

    /// 2x2 Matrix: 32 bit floating point components
    struct Float22
    {
        Float22() = default;

        Float22(const Float22 &) = default;
        Float22 &operator=(const Float22 &) = default;

        Float22(Float22 &&) = default;
        Float22 &operator=(Float22 &&) = default;

        constexpr Float22(float m00, float m01,
                          float m10, float m11) noexcept :
            _11(m00), _12(m01),
            _21(m10), _22(m11) {}
        explicit Float22(_In_reads_(4) const float *pArray) noexcept;

        float operator() (size_t r, size_t c) const noexcept { return m[r][c]; }
        float &operator() (size_t r, size_t c) noexcept { return m[r][c]; }

        const float *operator*() const noexcept { return &_11; }

        union
        {
            struct
            {
                float _11, _12;
                float _21, _22;
            };
            float m[2][2];
        };
    };

    /// 3x3 Matrix: 32 bit floating point components
    struct Float33
    {
        Float33() = default;

        Float33(const Float33 &) = default;
        Float33 &operator=(const Float33 &) = default;

        Float33(Float33 &&) = default;
        Float33 &operator=(Float33 &&) = default;

        constexpr Float33(float m00, float m01, float m02,
                          float m10, float m11, float m12,
                          float m20, float m21, float m22) noexcept :
            _11(m00), _12(m01), _13(m02),
            _21(m10), _22(m11), _23(m12),
            _31(m20), _32(m21), _33(m22) {}
        explicit Float33(_In_reads_(9) const float *pArray) noexcept;

        float operator() (size_t r, size_t c) const noexcept { return m[r][c]; }
        float &operator() (size_t r, size_t c) noexcept { return m[r][c]; }

        const float *operator*() const noexcept { return &_11; }

        union
        {
            struct
            {
                float _11, _12, _13;
                float _21, _22, _23;
                float _31, _32, _33;
            };
            float m[3][3];
        };
    };

    /// 4x4 Matrix: 32 bit floating point components
    struct Float44
    {
        Float44() = default;

        Float44(const Float44 &) = default;
        Float44 &operator=(const Float44 &) = default;

        Float44(Float44 &&) = default;
        Float44 &operator=(Float44 &&) = default;

        constexpr Float44(float m00, float m01, float m02, float m03,
                          float m10, float m11, float m12, float m13,
                          float m20, float m21, float m22, float m23,
                          float m30, float m31, float m32, float m33) noexcept :
            _11(m00), _12(m01), _13(m02), _14(m03),
            _21(m10), _22(m11), _23(m12), _24(m13),
            _31(m20), _32(m21), _33(m22), _34(m23),
            _41(m30), _42(m31), _43(m32), _44(m33) {}
        explicit Float44(_In_reads_(16) const float *pArray) noexcept;

        float operator() (size_t r, size_t c) const noexcept { return m[r][c]; }
        float &operator() (size_t r, size_t c) noexcept { return m[r][c]; }

        const float *operator*() const noexcept { return &_11; }

        union
        {
            struct
            {
                float _11, _12, _13, _14;
                float _21, _22, _23, _24;
                float _31, _32, _33, _34;
                float _41, _42, _43, _44;
            };
            float m[4][4];
        };
    };

    /// 2D vector with float components, derived from Float2, with extra functionality
    struct Vector2 : public Float2
    {
        Vector2() noexcept : Float2(0.f, 0.f) {}
        constexpr explicit Vector2(float x) noexcept : Float2(x, x) {}
        constexpr Vector2(float x, float y) noexcept : Float2(x, y) {}
        explicit Vector2(_In_reads_(2) const float *pArray) noexcept : Float2(pArray) {}
        Vector2(const Float2 &f) noexcept { this->x = f.x; this->y = f.y; }
        explicit Vector2(const Vector &v) noexcept { this->x = v.mF[0]; this->y = v.mF[1]; }

        Vector2(const Vector2 &) = default;
        Vector2 &operator=(const Vector2 &) = default;

        Vector2(Vector2 &&) = default;
        Vector2 &operator=(Vector2 &&) = default;

        operator Vector() const noexcept { return Vector { this->x, this->y, 0.f, 0.f }; }

        /// assignment operators
        Vector2 &operator+=(const Vector2 &v) noexcept { this->x += v.x; this->y += v.y; return *this; }
        Vector2 &operator-=(const Vector2 &v) noexcept { this->x -= v.x; this->y -= v.y; return *this; }
        Vector2 &operator*=(float s) noexcept { this->x *= s; this->y *= s; return *this; }
        Vector2 &operator/=(float s) noexcept { this->x /= s; this->y /= s; return *this; }

        /// dot product
        [[nodiscard]] float Dot(const Vector2 &v) const noexcept { return this->x * v.x + this->y * v.y; }

        /// squared length
        [[nodiscard]] float LengthSquared() const noexcept { return Dot(*this); }

        /// length
        [[nodiscard]] float Length() const noexcept;

        /// make the length one, false when the vector has no length, it is left as it is then
        bool Normalize() noexcept;

        static const Vector2 cZero;
        static const Vector2 cOne;
    };

    /// 3D vector with float components, derived from Float3, with extra functionality
    struct Vector3 : public Float3
    {
        Vector3() noexcept : Float3(0.f, 0.f, 0.f) {}
        constexpr explicit Vector3(float x) noexcept : Float3(x, x, x) {}
        constexpr Vector3(float x, float y, float z) noexcept : Float3(x, y, z) {}
        explicit Vector3(_In_reads_(3) const float *pArray) noexcept : Float3(pArray) {}
        Vector3(const Float3 &f) noexcept { this->x = f.x; this->y = f.y; this->z = f.z; }
        explicit Vector3(const Vector &v) noexcept { this->x = v.mF[0]; this->y = v.mF[1]; this->z = v.mF[2]; }

        Vector3(const Vector3 &) = default;
        Vector3 &operator=(const Vector3 &) = default;

        Vector3(Vector3 &&) = default;
        Vector3 &operator=(Vector3 &&) = default;

        operator Vector() const noexcept { return Vector { this->x, this->y, this->z, 0.f }; }

        /// assignment operators
        Vector3 &operator+=(const Vector3 &v) noexcept { this->x += v.x; this->y += v.y; this->z += v.z; return *this; }
        Vector3 &operator-=(const Vector3 &v) noexcept { this->x -= v.x; this->y -= v.y; this->z -= v.z; return *this; }
        Vector3 &operator*=(float s) noexcept { this->x *= s; this->y *= s; this->z *= s; return *this; }
        Vector3 &operator/=(float s) noexcept { this->x /= s; this->y /= s; this->z /= s; return *this; }

        /// dot product
        [[nodiscard]] float Dot(const Vector3 &v) const noexcept { return this->x * v.x + this->y * v.y + this->z * v.z; }

        /// cross product
        [[nodiscard]] Vector3 Cross(const Vector3 &v) const noexcept
        {
            return Vector3(this->y * v.z - this->z * v.y, this->z * v.x - this->x * v.z, this->x * v.y - this->y * v.x);
        }

        /// squared length
        [[nodiscard]] float LengthSquared() const noexcept { return Dot(*this); }

        /// length
        [[nodiscard]] float Length() const noexcept;

        /// make the length one, false when the vector has no length, it is left as it is then
        bool Normalize() noexcept;

        static const Vector3 cZero;
        static const Vector3 cOne;
    };

    /// 4D vector with float components, derived from Float4, with extra functionality
    struct Vector4 : public Float4
    {
        Vector4() noexcept : Float4(0.f, 0.f, 0.f, 0.f) {}
        constexpr explicit Vector4(float x) noexcept : Float4(x, x, x, x) {}
        constexpr Vector4(float x, float y, float z, float w) noexcept : Float4(x, y, z, w) {}
        explicit Vector4(_In_reads_(4) const float *pArray) noexcept : Float4(pArray) {}
        Vector4(const Float4 &f) noexcept { this->x = f.x; this->y = f.y; this->z = f.z; this->w = f.w; }
        explicit Vector4(const Vector &v) noexcept { this->x = v.mF[0]; this->y = v.mF[1]; this->z = v.mF[2]; this->w = v.mF[3]; }

        Vector4(const Vector4 &) = default;
        Vector4 &operator=(const Vector4 &) = default;

        Vector4(Vector4 &&) = default;
        Vector4 &operator=(Vector4 &&) = default;

        operator Vector() const noexcept { return Vector { this->x, this->y, this->z, this->w }; }

        /// assignment operators
        Vector4 &operator+=(const Vector4 &v) noexcept { this->x += v.x; this->y += v.y; this->z += v.z; this->w += v.w; return *this; }
        Vector4 &operator-=(const Vector4 &v) noexcept { this->x -= v.x; this->y -= v.y; this->z -= v.z; this->w -= v.w; return *this; }
        Vector4 &operator*=(float s) noexcept { this->x *= s; this->y *= s; this->z *= s; this->w *= s; return *this; }
        Vector4 &operator/=(float s) noexcept { this->x /= s; this->y /= s; this->z /= s; this->w /= s; return *this; }

        /// dot product
        [[nodiscard]] float Dot(const Vector4 &v) const noexcept { return this->x * v.x + this->y * v.y + this->z * v.z + this->w * v.w; }

        /// squared length
        [[nodiscard]] float LengthSquared() const noexcept { return Dot(*this); }

        /// length
        [[nodiscard]] float Length() const noexcept;

        /// make the length one, false when the vector has no length, it is left as it is then
        bool Normalize() noexcept;

        static const Vector4 cZero;
        static const Vector4 cOne;
    };

    /// binary and unary operators of the vectors
    inline Vector2 operator+(const Vector2 &a, const Vector2 &b) noexcept { return Vector2(a.x + b.x, a.y + b.y); }
    inline Vector2 operator-(const Vector2 &a, const Vector2 &b) noexcept { return Vector2(a.x - b.x, a.y - b.y); }
    inline Vector2 operator-(const Vector2 &v) noexcept { return Vector2(-v.x, -v.y); }
    inline Vector2 operator*(const Vector2 &v, float s) noexcept { return Vector2(v.x * s, v.y * s); }
    inline Vector2 operator*(float s, const Vector2 &v) noexcept { return Vector2(v.x * s, v.y * s); }
    inline Vector2 operator/(const Vector2 &v, float s) noexcept { return Vector2(v.x / s, v.y / s); }

    inline Vector3 operator+(const Vector3 &a, const Vector3 &b) noexcept { return Vector3(a.x + b.x, a.y + b.y, a.z + b.z); }
    inline Vector3 operator-(const Vector3 &a, const Vector3 &b) noexcept { return Vector3(a.x - b.x, a.y - b.y, a.z - b.z); }
    inline Vector3 operator-(const Vector3 &v) noexcept { return Vector3(-v.x, -v.y, -v.z); }
    inline Vector3 operator*(const Vector3 &v, float s) noexcept { return Vector3(v.x * s, v.y * s, v.z * s); }
    inline Vector3 operator*(float s, const Vector3 &v) noexcept { return Vector3(v.x * s, v.y * s, v.z * s); }
    inline Vector3 operator/(const Vector3 &v, float s) noexcept { return Vector3(v.x / s, v.y / s, v.z / s); }

    inline Vector4 operator+(const Vector4 &a, const Vector4 &b) noexcept { return Vector4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
    inline Vector4 operator-(const Vector4 &a, const Vector4 &b) noexcept { return Vector4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
    inline Vector4 operator-(const Vector4 &v) noexcept { return Vector4(-v.x, -v.y, -v.z, -v.w); }
    inline Vector4 operator*(const Vector4 &v, float s) noexcept { return Vector4(v.x * s, v.y * s, v.z * s, v.w * s); }
    inline Vector4 operator*(float s, const Vector4 &v) noexcept { return Vector4(v.x * s, v.y * s, v.z * s, v.w * s); }
    inline Vector4 operator/(const Vector4 &v, float s) noexcept { return Vector4(v.x / s, v.y / s, v.z / s, v.w / s); }

    /// 2x2 Matrix (assumes right-handed cooordinates)
    struct Matrix22 : public Float22
    {
        Matrix22() noexcept :
            Float22(1.f, 0.f,
                    0.f, 1.f) {}
        constexpr Matrix22(float m00, float m01,
                           float m10, float m11) noexcept :
            Float22(m00, m01,
                    m10, m11) {}
        explicit Matrix22(const Vector2 &r0, const Vector2 &r1) noexcept :
            Float22(r0.x, r0.y,
                    r1.x, r1.y) {}
        Matrix22(const Float22 &m) noexcept { memcpy(this, &m, sizeof(Float22)); }

        /// a row
        [[nodiscard]] Vector2 Row(size_t row) const noexcept { return Vector2(m[row][0], m[row][1]); }

        /// constants
        static const Matrix22 cIdentity;
    };

    /// 3x3 Matrix (assumes right-handed cooordinates)
    struct Matrix33 : public Float33
    {
        Matrix33() noexcept :
            Float33(1.f, 0.f, 0.f,
                    0.f, 1.f, 0.f,
                    0.f, 0.f, 1.f) {}
        constexpr Matrix33(float m00, float m01, float m02,
                           float m10, float m11, float m12,
                           float m20, float m21, float m22) noexcept :
            Float33(m00, m01, m02,
                    m10, m11, m12,
                    m20, m21, m22) {}
        explicit Matrix33(const Vector3 &r0, const Vector3 &r1, const Vector3 &r2) noexcept :
            Float33(r0.x, r0.y, r0.z,
                    r1.x, r1.y, r1.z,
                    r2.x, r2.y, r2.z) {}
        Matrix33(const Float33 &m) noexcept { memcpy(this, &m, sizeof(Float33)); }

        /// a row
        [[nodiscard]] Vector3 Row(size_t row) const noexcept { return Vector3(m[row][0], m[row][1], m[row][2]); }

        /// determinant
        [[nodiscard]] float Determinant() const noexcept;

        /// inverse, false when the matrix has none, its rows are flat, the result is left as it is then
        bool Inverse(Matrix33 &result) const noexcept;

        /// constants
        static const Matrix33 cIdentity;
    };

    /// a row vector times a matrix, the rows of the matrix summed by the components of the vector
    Vector3 operator*(const Vector3 &v, const Matrix33 &m) noexcept;

    /// 4x4 Matrix (assumes right-handed cooordinates)
    struct Matrix44 : public Float44
    {
        Matrix44() noexcept :
            Float44(1.f, 0.f, 0.f, 0.f,
                    0.f, 1.f, 0.f, 0.f,
                    0.f, 0.f, 1.f, 0.f,
                    0.f, 0.f, 0.f, 1.f) {}
        constexpr Matrix44(float m00, float m01, float m02, float m03,
                           float m10, float m11, float m12, float m13,
                           float m20, float m21, float m22, float m23,
                           float m30, float m31, float m32, float m33) noexcept :
            Float44(m00, m01, m02, m03,
                    m10, m11, m12, m13,
                    m20, m21, m22, m23,
                    m30, m31, m32, m33) {}
        explicit Matrix44(const Vector3 &r0, const Vector3 &r1, const Vector3 &r2) noexcept :
            Float44(r0.x, r0.y, r0.z, 0.f,
                    r1.x, r1.y, r1.z, 0.f,
                    r2.x, r2.y, r2.z, 0.f,
                    0.f,  0.f,  0.f,  1.f) {}
        explicit Matrix44(const Vector4 &r0, const Vector4 &r1, const Vector4 &r2, const Vector4 &r3) noexcept :
            Float44(r0.x, r0.y, r0.z, r0.w,
                    r1.x, r1.y, r1.z, r1.w,
                    r2.x, r2.y, r2.z, r2.w,
                    r3.x, r3.y, r3.z, r3.w) {}
        Matrix44(const Float44 &m) noexcept { memcpy(this, &m, sizeof(Float44)); }
        Matrix44(const Float33 &m) noexcept;

        /// a row
        [[nodiscard]] Vector4 Row(size_t row) const noexcept { return Vector4(m[row][0], m[row][1], m[row][2], m[row][3]); }

        /// the first three components of a row, of a world matrix an axis (rows 0 to 2) or the position (row 3)
        [[nodiscard]] Vector3 Row3(size_t row) const noexcept { return Vector3(m[row][0], m[row][1], m[row][2]); }

        /// assignment operators
        Matrix44 &operator+=(const Matrix44 &m) noexcept;
        Matrix44 &operator-=(const Matrix44 &m) noexcept;
        Matrix44 &operator*=(const Matrix44 &m) noexcept;
        Matrix44 &operator*=(float s) noexcept;
        Matrix44 &operator/=(float s) noexcept;

        /// static functions
        static Matrix44 Translation(const Vector3 &position) noexcept;
        static Matrix44 Translation(float x, float y, float z) noexcept;

        static Matrix44 Scale(const Vector3 &scale) noexcept;
        static Matrix44 Scale(float xs, float ys, float zs) noexcept;
        static Matrix44 Scale(float scale) noexcept;

        static Matrix44 RotationX(float radian) noexcept;
        static Matrix44 RotationY(float radian) noexcept;
        static Matrix44 RotationZ(float radian) noexcept;

        static Matrix44 FromAxisAngle(const Vector3 &axis, float angle) noexcept;

        static Matrix44 PerspectiveFieldOfView(float fov, float aspectRatio, float nearPlane, float farPlane) noexcept;
        static Matrix44 Perspective(float width, float height, float nearPlane, float farPlane) noexcept;
        static Matrix44 PerspectiveOffCenter(float left, float right, float bottom, float top, float nearPlane, float farPlane) noexcept;
        static Matrix44 Orthographic(float width, float height, float zNearPlane, float zFarPlane) noexcept;
        static Matrix44 OrthographicOffCenter(float left, float right, float bottom, float top, float zNearPlane, float zFarPlane) noexcept;

        static Matrix44 LookAt(const Vector3 &position, const Vector3 &target, const Vector3 &up) noexcept;
        static Matrix44 World(const Vector3 &position, const Vector3 &forward, const Vector3 &up) noexcept;

        static Matrix44 FromQuaternion(const Quaternion &quat) noexcept;

        /// constants
        static const Matrix44 cIdentity;
    };

    /// binary operators
    Matrix44 operator+(const Matrix44 &m1, const Matrix44 &m2) noexcept;
    Matrix44 operator-(const Matrix44 &m1, const Matrix44 &m2) noexcept;
    Matrix44 operator*(const Matrix44 &m1, const Matrix44 &m2) noexcept;
    Matrix44 operator*(const Matrix44 &m, float s) noexcept;
    Matrix44 operator*(float s, const Matrix44 &m) noexcept;
    Matrix44 operator/(const Matrix44 &m, float s) noexcept;
    Matrix44 operator/(const Matrix44 &m1, const Matrix44 &m2) noexcept;

    /// element-wise divide
    Matrix44 operator/(float s, const Matrix44 &m) noexcept;

    struct Quaternion : public Float4
    {
        Quaternion() noexcept : Float4(0.f, 0.f, 0.f, 1.f) {}
        constexpr Quaternion(float x, float y, float z, float w) noexcept : Float4(x, y, z, w) {}
        Quaternion(const Vector3 &v, float scalar) noexcept : Float4(v.x, v.y, v.z, scalar) {}
        explicit Quaternion(const Vector4 &v) noexcept : Float4(v.x, v.y, v.z, v.w) {}
        explicit Quaternion(_In_reads_(4) const float *pArray) noexcept : Float4(pArray) {}
        Quaternion(const Float4 &q) noexcept { this->x = q.x; this->y = q.y; this->z = q.z; this->w = q.w; }
        explicit Quaternion(const Vector &F) noexcept { this->x = F.mF[0]; this->y = F.mF[1]; this->z = F.mF[2]; this->w = F.mF[3]; }

        Quaternion(const Quaternion &) = default;
        Quaternion &operator=(const Quaternion &) = default;

        Quaternion(Quaternion &&) = default;
        Quaternion &operator=(Quaternion &&) = default;

        operator Vector() const noexcept { return Vector { this->x, this->y, this->z, this->w }; }

        /// rotation about an axis by an angle in radians, the axis needs no unit length
        static Quaternion FromAxisAngle(const Vector3 &axis, float angle) noexcept;

        /// rotates about y-axis (yaw), then x-axis (pitch), then z-axis (roll)
        static Quaternion FromYawPitchRoll(float yaw, float pitch, float roll) noexcept;

        /// rotates about y-axis (angles.y), then x-axis (angles.x), then z-axis (angles.z)
        static Quaternion FromYawPitchRoll(const Vector3 &angles) noexcept;

        /// constructs a quaternion from a rotation matrix, the matrix needs to be orthonormal
        static Quaternion FromRotationMatrix(const Matrix44 &M) noexcept;

        /// euler angles in degrees about the x-axis (pitch), the y-axis (yaw) and the z-axis (roll), FromYawPitchRoll(y, x, z) gives the rotation back
        Vector3 ToEulerAngles() const noexcept;

        /// quaternion operations
        float Length() const noexcept;

        void Normalize() noexcept;

        void Conjugate() noexcept;

        void Inverse(Quaternion &result) const noexcept;

        float Dot(const Quaternion &Q) const noexcept;

        void RotateTowards(const Quaternion &target, float maxAngle) noexcept;

        /// a vector turned by the rotation, the quaternion needs a unit length
        [[nodiscard]] Vector3 Rotate(const Vector3 &vector) const noexcept;

        /// constants
        static const Quaternion cIdentity;
    };

    /// binary operators
    Quaternion operator+(const Quaternion &q1, const Quaternion &q2) noexcept;
    Quaternion operator-(const Quaternion &q1, const Quaternion &q2) noexcept;
    Quaternion operator*(const Quaternion &q1, const Quaternion &q2) noexcept;
    Quaternion operator*(const Quaternion &q, float s) noexcept;
    Quaternion operator*(float s, const Quaternion &q) noexcept;
    Quaternion operator/(const Quaternion &q1, const Quaternion &q2) noexcept;

    /// box along the axes, empty until a point is added
    struct Bounds
    {
        /// add a point, the box grows to hold it
        void Add(const Vector3 &point) noexcept
        {
            mMin = Vector3((std::min)(mMin.x, point.x), (std::min)(mMin.y, point.y), (std::min)(mMin.z, point.z));
            mMax = Vector3((std::max)(mMax.x, point.x), (std::max)(mMax.y, point.y), (std::max)(mMax.z, point.z));
        }

        /// whether no point was added
        [[nodiscard]] bool IsEmpty() const noexcept { return (mMin.x > mMax.x) || (mMin.y > mMax.y) || (mMin.z > mMax.z); }

        /// center
        [[nodiscard]] Vector3 Center() const noexcept { return (mMin + mMax) * 0.5f; }

        /// size along each axis
        [[nodiscard]] Vector3 Size() const noexcept { return mMax - mMin; }

        /// smallest corner, above the largest one while the box is empty
        Vector3 mMin { (std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)() };

        /// largest corner
        Vector3 mMax { (std::numeric_limits<float>::lowest)(), (std::numeric_limits<float>::lowest)(), (std::numeric_limits<float>::lowest)() };
    };

    /// half line from an origin along a direction, the direction needs no unit length, a distance along the ray is in lengths of the direction
    struct Ray
    {
        Ray() = default;
        constexpr Ray(const Vector3 &origin, const Vector3 &direction) noexcept : mOrigin(origin), mDirection(direction) {}

        /// the point at a distance along the ray
        [[nodiscard]] Vector3 GetPoint(float distance) const noexcept { return mOrigin + mDirection * distance; }

        /// distance along the ray where it meets a plane through a point, false when the ray is parallel to the plane or the plane is behind its origin
        bool IntersectPlane(const Vector3 &point, const Vector3 &normal, float &distance) const noexcept;

        /// distance along the ray where it enters a box, 0 when its origin is inside, false when it misses the box or the box is behind its origin
        bool IntersectBounds(const Bounds &bounds, float &distance) const noexcept;

        /// distance along the ray where it meets a triangle, from either side, false when it misses the triangle, the triangle has no area or is behind its origin
        bool IntersectTriangle(const Vector3 &a, const Vector3 &b, const Vector3 &c, float &distance) const noexcept;

        /// origin
        Vector3 mOrigin;

        /// direction
        Vector3 mDirection;
    };
}
