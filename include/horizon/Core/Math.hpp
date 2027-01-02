/**
 * @file Math.hpp
 * @brief Right-handed 3D math primitives (Vec3, Mat4, AABB, Ray) and angle helpers.
 */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace horizon
{
    /// @brief Mathematical constant pi in single precision.
    inline constexpr float kPi = 3.14159265358979323846f;

    /// @brief Converts an angle from degrees to radians.
    [[nodiscard]] inline constexpr float toRadians(float degrees) noexcept
    {
        return degrees * kPi / 180.0f;
    }

    /// @brief Converts an angle from radians to degrees.
    [[nodiscard]] inline constexpr float toDegrees(float radians) noexcept
    {
        return radians * 180.0f / kPi;
    }

    /// @brief Returns true when two floats differ by at most @p epsilon.
    [[nodiscard]] inline bool nearlyEqual(
        float a,
        float b,
        float epsilon = 1e-4f
    ) noexcept
    {
        return std::fabs(a - b) <= epsilon;
    }

    /// @brief Three-component floating-point vector in Horizon Engine's right-handed coordinate space.
    struct Vec3
    {
        float x;
        float y;
        float z;

        constexpr Vec3() noexcept
            : x(0.0f), y(0.0f), z(0.0f)
        {
        }

        constexpr Vec3(float xValue, float yValue, float zValue) noexcept
            : x(xValue), y(yValue), z(zValue)
        {
        }

        [[nodiscard]] constexpr Vec3 operator+(const Vec3& other) const noexcept
        {
            return Vec3(x + other.x, y + other.y, z + other.z);
        }

        [[nodiscard]] constexpr Vec3 operator-(const Vec3& other) const noexcept
        {
            return Vec3(x - other.x, y - other.y, z - other.z);
        }

        [[nodiscard]] constexpr Vec3 operator-() const noexcept
        {
            return Vec3(-x, -y, -z);
        }

        [[nodiscard]] constexpr Vec3 operator*(float scalar) const noexcept
        {
            return Vec3(x * scalar, y * scalar, z * scalar);
        }

        [[nodiscard]] constexpr Vec3 operator*(const Vec3& other) const noexcept
        {
            return Vec3(x * other.x, y * other.y, z * other.z);
        }

        [[nodiscard]] constexpr Vec3 operator/(float scalar) const noexcept
        {
            return Vec3(x / scalar, y / scalar, z / scalar);
        }

        constexpr Vec3& operator+=(const Vec3& other) noexcept
        {
            x += other.x;
            y += other.y;
            z += other.z;
            return *this;
        }

        constexpr Vec3& operator-=(const Vec3& other) noexcept
        {
            x -= other.x;
            y -= other.y;
            z -= other.z;
            return *this;
        }

        constexpr Vec3& operator*=(float scalar) noexcept
        {
            x *= scalar;
            y *= scalar;
            z *= scalar;
            return *this;
        }

        [[nodiscard]] constexpr bool operator==(const Vec3& other) const noexcept
        {
            return x == other.x && y == other.y && z == other.z;
        }

        [[nodiscard]] constexpr bool operator!=(const Vec3& other) const noexcept
        {
            return !(*this == other);
        }

        [[nodiscard]] constexpr float dot(const Vec3& other) const noexcept
        {
            return x * other.x + y * other.y + z * other.z;
        }

        [[nodiscard]] constexpr Vec3 cross(const Vec3& other) const noexcept
        {
            return Vec3(
                y * other.z - z * other.y,
                z * other.x - x * other.z,
                x * other.y - y * other.x
            );
        }

        [[nodiscard]] constexpr float lengthSquared() const noexcept
        {
            return x * x + y * y + z * z;
        }

        [[nodiscard]] float length() const noexcept
        {
            return std::sqrt(lengthSquared());
        }

        [[nodiscard]] Vec3 normalized() const noexcept
        {
            const float len = length();
            if (len <= 1e-6f)
            {
                return Vec3(0.0f, 0.0f, 0.0f);
            }
            return Vec3(x / len, y / len, z / len);
        }

        [[nodiscard]] bool isFinite() const noexcept
        {
            return std::isfinite(x) &&
                   std::isfinite(y) &&
                   std::isfinite(z);
        }

        [[nodiscard]] static constexpr Vec3 min(const Vec3& a, const Vec3& b) noexcept
        {
            return Vec3(
                a.x < b.x ? a.x : b.x,
                a.y < b.y ? a.y : b.y,
                a.z < b.z ? a.z : b.z
            );
        }

        [[nodiscard]] static constexpr Vec3 max(const Vec3& a, const Vec3& b) noexcept
        {
            return Vec3(
                a.x > b.x ? a.x : b.x,
                a.y > b.y ? a.y : b.y,
                a.z > b.z ? a.z : b.z
            );
        }

        [[nodiscard]] static constexpr Vec3 lerp(
            const Vec3& a,
            const Vec3& b,
            float t
        ) noexcept
        {
            return Vec3(
                a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t
            );
        }
    };

    inline constexpr Vec3 operator*(float scalar, const Vec3& v) noexcept
    {
        return v * scalar;
    }

    /// @brief Column-major 4x4 transformation and projection matrix.
    struct Mat4
    {
        std::array<float, 16> m{};

        [[nodiscard]] const float* data() const noexcept
        {
            return m.data();
        }

        [[nodiscard]] float* data() noexcept
        {
            return m.data();
        }

        [[nodiscard]] float& operator[](std::size_t index) noexcept
        {
            return m[index];
        }

        [[nodiscard]] float operator[](std::size_t index) const noexcept
        {
            return m[index];
        }

        [[nodiscard]] static constexpr Mat4 identity() noexcept
        {
            Mat4 result{};
            result.m[0] = 1.0f;
            result.m[5] = 1.0f;
            result.m[10] = 1.0f;
            result.m[15] = 1.0f;
            return result;
        }

        [[nodiscard]] static Mat4 multiply(const Mat4& a, const Mat4& b) noexcept
        {
            Mat4 result{};
            for (int col = 0; col < 4; ++col)
            {
                for (int row = 0; row < 4; ++row)
                {
                    float sum = 0.0f;
                    for (int k = 0; k < 4; ++k)
                    {
                        sum += a.m[static_cast<std::size_t>(k * 4 + row)] *
                               b.m[static_cast<std::size_t>(col * 4 + k)];
                    }
                    result.m[static_cast<std::size_t>(col * 4 + row)] = sum;
                }
            }
            return result;
        }

        [[nodiscard]] Vec3 transformPoint(const Vec3& p) const noexcept
        {
            const float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
            const float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
            const float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
            const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
            if (std::fabs(w) > 1e-6f && std::fabs(w - 1.0f) > 1e-6f)
            {
                return Vec3(x / w, y / w, z / w);
            }
            return Vec3(x, y, z);
        }

        [[nodiscard]] Vec3 transformDirection(const Vec3& d) const noexcept
        {
            return Vec3(
                m[0] * d.x + m[4] * d.y + m[8] * d.z,
                m[1] * d.x + m[5] * d.y + m[9] * d.z,
                m[2] * d.x + m[6] * d.y + m[10] * d.z
            );
        }

        [[nodiscard]] static Mat4 translation(const Vec3& t) noexcept
        {
            Mat4 result = identity();
            result.m[12] = t.x;
            result.m[13] = t.y;
            result.m[14] = t.z;
            return result;
        }

        [[nodiscard]] static Mat4 scale(const Vec3& s) noexcept
        {
            Mat4 result = identity();
            result.m[0] = s.x;
            result.m[5] = s.y;
            result.m[10] = s.z;
            return result;
        }

        [[nodiscard]] static Mat4 rotationX(float radians) noexcept
        {
            Mat4 result = identity();
            const float c = std::cos(radians);
            const float s = std::sin(radians);
            result.m[5] = c;
            result.m[6] = s;
            result.m[9] = -s;
            result.m[10] = c;
            return result;
        }

        [[nodiscard]] static Mat4 rotationY(float radians) noexcept
        {
            Mat4 result = identity();
            const float c = std::cos(radians);
            const float s = std::sin(radians);
            result.m[0] = c;
            result.m[2] = -s;
            result.m[8] = s;
            result.m[10] = c;
            return result;
        }

        [[nodiscard]] static Mat4 rotationZ(float radians) noexcept
        {
            Mat4 result = identity();
            const float c = std::cos(radians);
            const float s = std::sin(radians);
            result.m[0] = c;
            result.m[1] = s;
            result.m[4] = -s;
            result.m[5] = c;
            return result;
        }

        [[nodiscard]] static Mat4 perspective(
            float fovRadians,
            float aspect,
            float nearPlane,
            float farPlane
        ) noexcept
        {
            Mat4 result{};
            const float safeAspect = aspect > 1e-6f ? aspect : 1.0f;
            const float tanHalfFov = std::tan(fovRadians * 0.5f);
            result.m[0] = 1.0f / (safeAspect * tanHalfFov);
            result.m[5] = 1.0f / tanHalfFov;
            result.m[10] = -(farPlane + nearPlane) / (farPlane - nearPlane);
            result.m[11] = -1.0f;
            result.m[14] = -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane);
            return result;
        }

        [[nodiscard]] static Mat4 orthographic(
            float left, float right,
            float bottom, float top,
            float nearPlane, float farPlane
        ) noexcept
        {
            Mat4 result = identity();
            const float rl = (right - left) != 0.0f ? (right - left) : 1.0f;
            const float tb = (top - bottom) != 0.0f ? (top - bottom) : 1.0f;
            const float fn = (farPlane - nearPlane) != 0.0f ? (farPlane - nearPlane) : 1.0f;
            result.m[0] = 2.0f / rl;
            result.m[5] = 2.0f / tb;
            result.m[10] = -2.0f / fn;
            result.m[12] = -(right + left) / rl;
            result.m[13] = -(top + bottom) / tb;
            result.m[14] = -(farPlane + nearPlane) / fn;
            return result;
        }

        [[nodiscard]] static Mat4 lookAt(
            const Vec3& eye,
            const Vec3& center,
            const Vec3& worldUp
        ) noexcept
        {
            const Vec3 forward = (center - eye).normalized();
            const Vec3 right = forward.cross(worldUp).normalized();
            const Vec3 up = right.cross(forward).normalized();

            Mat4 result = identity();
            result.m[0] = right.x;
            result.m[1] = up.x;
            result.m[2] = -forward.x;

            result.m[4] = right.y;
            result.m[5] = up.y;
            result.m[6] = -forward.y;

            result.m[8] = right.z;
            result.m[9] = up.z;
            result.m[10] = -forward.z;

            result.m[12] = -right.dot(eye);
            result.m[13] = -up.dot(eye);
            result.m[14] = forward.dot(eye);
            return result;
        }

        [[nodiscard]] static Mat4 fromTRS(
            const Vec3& pos,
            const Vec3& rotDegrees,
            const Vec3& scl
        ) noexcept
        {
            const Mat4 t = translation(pos);
            const Mat4 rx = rotationX(toRadians(rotDegrees.x));
            const Mat4 ry = rotationY(toRadians(rotDegrees.y));
            const Mat4 rz = rotationZ(toRadians(rotDegrees.z));
            const Mat4 s = scale(scl);
            return multiply(t, multiply(rz, multiply(ry, multiply(rx, s))));
        }

        // Returns column-major 3x3 normal matrix (inverse-transpose of upper-left 3x3).
        [[nodiscard]] std::array<float, 9> normalMatrix3x3() const noexcept
        {
            const float a00 = m[0], a01 = m[4], a02 = m[8];
            const float a10 = m[1], a11 = m[5], a12 = m[9];
            const float a20 = m[2], a21 = m[6], a22 = m[10];

            const float c00 = a11 * a22 - a12 * a21;
            const float c01 = -(a10 * a22 - a12 * a20);
            const float c02 = a10 * a21 - a11 * a20;

            const float c10 = -(a01 * a22 - a02 * a21);
            const float c11 = a00 * a22 - a02 * a20;
            const float c12 = -(a00 * a21 - a01 * a20);

            const float c20 = a01 * a12 - a02 * a11;
            const float c21 = -(a00 * a12 - a02 * a10);
            const float c22 = a00 * a11 - a01 * a10;

            const float det = a00 * c00 + a01 * c01 + a02 * c02;
            if (std::fabs(det) <= 1e-8f)
            {
                return { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };
            }

            const float invDet = 1.0f / det;
            // Column-major storage of cofactor matrix / det (= inverse^T).
            return {
                c00 * invDet, c10 * invDet, c20 * invDet,
                c01 * invDet, c11 * invDet, c21 * invDet,
                c02 * invDet, c12 * invDet, c22 * invDet
            };
        }
    };

    /// @brief Axis-aligned bounding box defined by minimum and maximum corner points.
    struct AABB
    {
        Vec3 min;
        Vec3 max;

        constexpr AABB() noexcept
            : min(-0.5f, -0.5f, -0.5f), max(0.5f, 0.5f, 0.5f)
        {
        }

        constexpr AABB(const Vec3& minPoint, const Vec3& maxPoint) noexcept
            : min(minPoint), max(maxPoint)
        {
        }

        [[nodiscard]] static constexpr AABB fromCenterHalfExtents(
            const Vec3& center,
            const Vec3& halfExtents
        ) noexcept
        {
            return AABB(center - halfExtents, center + halfExtents);
        }

        [[nodiscard]] constexpr Vec3 center() const noexcept
        {
            return (min + max) * 0.5f;
        }

        [[nodiscard]] constexpr Vec3 size() const noexcept
        {
            return max - min;
        }

        [[nodiscard]] constexpr Vec3 halfExtents() const noexcept
        {
            return (max - min) * 0.5f;
        }

        [[nodiscard]] constexpr bool intersects(const AABB& other) const noexcept
        {
            return (min.x <= other.max.x && max.x >= other.min.x) &&
                   (min.y <= other.max.y && max.y >= other.min.y) &&
                   (min.z <= other.max.z && max.z >= other.min.z);
        }

        [[nodiscard]] constexpr bool contains(const Vec3& point) const noexcept
        {
            return point.x >= min.x && point.x <= max.x &&
                   point.y >= min.y && point.y <= max.y &&
                   point.z >= min.z && point.z <= max.z;
        }

        [[nodiscard]] bool isValid() const noexcept
        {
            return min.isFinite() && max.isFinite() &&
                   min.x <= max.x && min.y <= max.y && min.z <= max.z;
        }

        void expand(const Vec3& point) noexcept
        {
            min = Vec3::min(min, point);
            max = Vec3::max(max, point);
        }
    };

    /// @brief Infinite half-line ray with origin and normalized direction vector.
    struct Ray
    {
        Vec3 origin;
        Vec3 direction;

        constexpr Ray() noexcept
            : origin(0.0f, 0.0f, 0.0f), direction(0.0f, 0.0f, -1.0f)
        {
        }

        Ray(const Vec3& rayOrigin, const Vec3& rayDirection) noexcept
            : origin(rayOrigin), direction(rayDirection.normalized())
        {
        }

        [[nodiscard]] constexpr Vec3 pointAt(float t) const noexcept
        {
            return origin + direction * t;
        }

        [[nodiscard]] bool intersectAABB(
            const AABB& box,
            float& tHit,
            Vec3* hitNormal = nullptr
        ) const noexcept
        {
            float tMin = 0.0f;
            float tMax = 1e30f;
            Vec3 minNormal(0.0f, 0.0f, 0.0f);

            const float o[3] = { origin.x, origin.y, origin.z };
            const float d[3] = { direction.x, direction.y, direction.z };
            const float bmin[3] = { box.min.x, box.min.y, box.min.z };
            const float bmax[3] = { box.max.x, box.max.y, box.max.z };

            for (int axis = 0; axis < 3; ++axis)
            {
                if (std::fabs(d[axis]) < 1e-6f)
                {
                    if (o[axis] < bmin[axis] || o[axis] > bmax[axis])
                    {
                        return false;
                    }
                    continue;
                }

                const float invD = 1.0f / d[axis];
                float t1 = (bmin[axis] - o[axis]) * invD;
                float t2 = (bmax[axis] - o[axis]) * invD;
                float sign = -1.0f;

                if (t1 > t2)
                {
                    std::swap(t1, t2);
                    sign = 1.0f;
                }

                if (t1 > tMin)
                {
                    tMin = t1;
                    minNormal = Vec3(0.0f, 0.0f, 0.0f);
                    if (axis == 0) minNormal.x = sign;
                    else if (axis == 1) minNormal.y = sign;
                    else minNormal.z = sign;
                }

                tMax = std::min(tMax, t2);
                if (tMin > tMax)
                {
                    return false;
                }
            }

            if (tMin < 0.0f)
            {
                return false;
            }

            tHit = tMin;
            if (hitNormal != nullptr)
            {
                *hitNormal = minNormal;
            }
            return true;
        }
    };
}
