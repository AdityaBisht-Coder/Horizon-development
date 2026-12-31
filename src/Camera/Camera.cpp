#include "horizon/Camera.hpp"

#include "horizon/Core/Math.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    Camera::Camera()
        : position{ 0.0f, 2.2f, 6.5f },
          pivot{ 0.0f, 0.5f, 0.0f },
          front{ 0.0f, 0.0f, -1.0f },
          up{ 0.0f, 1.0f, 0.0f },
          right{ 1.0f, 0.0f, 0.0f },
          worldUp{ 0.0f, 1.0f, 0.0f },
          yaw(-90.0f),
          pitch(-14.0f),
          orbitDistance(7.0f),
          movementSpeed(6.0f),
          mouseSensitivity(0.12f),
          zoom(45.0f),
          viewMatrix{}
    {
        updateVectors();
        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::processKeyboard(
        CameraDirection direction,
        float deltaTime
    )
    {
        const float velocity = movementSpeed * deltaTime;

        switch (direction)
        {
        case CameraDirection::Forward:
            for (int i = 0; i < 3; ++i)
                position[i] += front[i] * velocity;
            break;

        case CameraDirection::Backward:
            for (int i = 0; i < 3; ++i)
                position[i] -= front[i] * velocity;
            break;

        case CameraDirection::Left:
            for (int i = 0; i < 3; ++i)
                position[i] -= right[i] * velocity;
            break;

        case CameraDirection::Right:
            for (int i = 0; i < 3; ++i)
                position[i] += right[i] * velocity;
            break;

        case CameraDirection::Up:
            for (int i = 0; i < 3; ++i)
                position[i] += worldUp[i] * velocity;
            break;

        case CameraDirection::Down:
            for (int i = 0; i < 3; ++i)
                position[i] -= worldUp[i] * velocity;
            break;
        }

        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::processMouseMovement(
        float xOffset,
        float yOffset,
        bool constrainPitch
    )
    {
        xOffset *= mouseSensitivity;
        yOffset *= mouseSensitivity;

        yaw += xOffset;
        pitch += yOffset;

        if (constrainPitch)
        {
            pitch = std::clamp(pitch, -89.0f, 89.0f);
        }

        updateVectors();
        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::processMouseScroll(float yOffset)
    {
        zoom -= yOffset * 2.0f;
        zoom = std::clamp(zoom, 10.0f, 90.0f);
    }

    void Camera::orbit(float deltaX, float deltaY)
    {
        yaw += deltaX * orbitSensitivity;
        pitch = std::clamp(pitch - deltaY * orbitSensitivity, -89.0f, 89.0f);
        updateVectors();
        updatePositionFromPivot();
        updateViewMatrix();
    }

    void Camera::pan(float deltaX, float deltaY)
    {
        const float scale = (projectionMode == ProjectionMode::Orthographic)
            ? (orthoSize * panSensitivity * 1.4f)
            : (std::max(1.0f, orbitDistance) * panSensitivity);

        const Vec3 r(right[0], right[1], right[2]);
        const Vec3 u(up[0], up[1], up[2]);
        const Vec3 offset = r * (-deltaX * scale) + u * (deltaY * scale);

        position[0] += offset.x;
        position[1] += offset.y;
        position[2] += offset.z;

        pivot[0] += offset.x;
        pivot[1] += offset.y;
        pivot[2] += offset.z;

        updateViewMatrix();
    }

    void Camera::zoomToPivot(float scrollDelta)
    {
        if (std::fabs(scrollDelta) <= 1e-6f) return;

        // Smooth exponential zoom prevents sudden jumps at close or far distances.
        const float factor = std::exp(-scrollDelta * zoomSensitivity);

        if (projectionMode == ProjectionMode::Orthographic)
        {
            orthoSize = std::clamp(orthoSize * factor, 1.0f, 100.0f);
        }
        else
        {
            orbitDistance = std::clamp(orbitDistance * factor, minZoomDistance, maxZoomDistance);
            updatePositionFromPivot();
            updateViewMatrix();
        }
    }

    void Camera::focusOnBounds(const Vec3& center, float boundsRadius)
    {
        pivot[0] = center.x;
        pivot[1] = center.y;
        pivot[2] = center.z;

        const float safeRadius = std::max(0.35f, boundsRadius);
        const float halfFovRad = toRadians(std::clamp(zoom, 10.0f, 90.0f) * 0.5f);
        const float fitDist = (safeRadius / std::sin(halfFovRad)) * 1.35f;

        if (projectionMode == ProjectionMode::Orthographic)
        {
            orthoSize = std::clamp(safeRadius * 3.2f, 2.0f, 80.0f);
            orbitDistance = std::clamp(std::max(orbitDistance, safeRadius * 4.0f), minZoomDistance, maxZoomDistance);
        }
        else
        {
            orbitDistance = std::clamp(fitDist, minZoomDistance, maxZoomDistance);
        }

        updateVectors();
        updatePositionFromPivot();
        updateViewMatrix();
    }

    void Camera::resetSceneView()
    {
        pivot[0] = 0.0f;
        pivot[1] = 0.5f;
        pivot[2] = 0.0f;
        yaw = -90.0f;
        pitch = -20.0f;
        orbitDistance = 10.5f;
        zoom = 45.0f;
        orthoSize = 10.0f;
        updateVectors();
        updatePositionFromPivot();
        updateViewMatrix();
    }

    void Camera::setPivot(const Vec3& newPivot)
    {
        pivot[0] = newPivot.x;
        pivot[1] = newPivot.y;
        pivot[2] = newPivot.z;
        const Vec3 pos(position[0], position[1], position[2]);
        orbitDistance = std::clamp((pos - newPivot).length(), minZoomDistance, maxZoomDistance);
        updateViewMatrix();
    }

    Vec3 Camera::getPivot() const noexcept
    {
        return Vec3(pivot[0], pivot[1], pivot[2]);
    }

    void Camera::setOrbitDistance(float distance)
    {
        orbitDistance = std::clamp(distance, minZoomDistance, maxZoomDistance);
        updatePositionFromPivot();
        updateViewMatrix();
    }

    float Camera::getOrbitDistance() const noexcept
    {
        return orbitDistance;
    }

    void Camera::setZoomLimits(float minDist, float maxDist) noexcept
    {
        minZoomDistance = std::max(0.2f, minDist);
        maxZoomDistance = std::max(minZoomDistance + 0.5f, maxDist);
        orbitDistance = std::clamp(orbitDistance, minZoomDistance, maxZoomDistance);
    }

    float Camera::getMinZoomDistance() const noexcept { return minZoomDistance; }
    float Camera::getMaxZoomDistance() const noexcept { return maxZoomDistance; }
    void Camera::setZoomSensitivity(float sensitivity) noexcept { zoomSensitivity = std::clamp(sensitivity, 0.01f, 1.0f); }
    float Camera::getZoomSensitivity() const noexcept { return zoomSensitivity; }
    void Camera::setOrbitSensitivity(float sensitivity) noexcept { orbitSensitivity = std::clamp(sensitivity, 0.02f, 2.0f); }
    void Camera::setPanSensitivity(float sensitivity) noexcept { panSensitivity = std::clamp(sensitivity, 0.0002f, 0.02f); }

    Mat4 Camera::getViewMatrixMat4() const noexcept
    {
        Mat4 result{};
        for (std::size_t i = 0; i < 16; ++i) result[i] = viewMatrix[i];
        return result;
    }

    Mat4 Camera::getProjectionMatrix(float aspectRatio, float nearPlane, float farPlane) const noexcept
    {
        const float aspect = aspectRatio > 1e-4f ? aspectRatio : 1.0f;
        if (projectionMode == ProjectionMode::Orthographic)
        {
            const float halfH = orthoSize * 0.5f;
            const float halfW = halfH * aspect;
            return Mat4::orthographic(-halfW, halfW, -halfH, halfH, nearPlane, farPlane);
        }
        return Mat4::perspective(toRadians(zoom), aspect, nearPlane, farPlane);
    }

    void Camera::setPosition(float x, float y, float z)
    {
        position[0] = x;
        position[1] = y;
        position[2] = z;
        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::setYawPitch(float newYaw, float newPitch)
    {
        yaw = newYaw;
        pitch = std::clamp(newPitch, -89.0f, 89.0f);
        updateVectors();
        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::setZoom(float newZoom)
    {
        zoom = std::clamp(newZoom, 10.0f, 90.0f);
    }

    void Camera::lookAt(float targetX, float targetY, float targetZ)
    {
        const Vec3 dir = Vec3(
            targetX - position[0],
            targetY - position[1],
            targetZ - position[2]
        );
        const float dist = dir.length();
        if (dist <= 1e-6f)
        {
            return;
        }
        const Vec3 ndir = dir / dist;

        pivot[0] = targetX;
        pivot[1] = targetY;
        pivot[2] = targetZ;
        orbitDistance = std::clamp(dist, minZoomDistance, maxZoomDistance);

        pitch = std::clamp(toDegrees(std::asin(std::clamp(ndir.y, -1.0f, 1.0f))), -89.0f, 89.0f);
        yaw = toDegrees(std::atan2(ndir.z, ndir.x));
        updateVectors();
        updateViewMatrix();
    }

    void Camera::setBasis(const Vec3& pos, const Vec3& forward, const Vec3& upDir) noexcept
    {
        if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z)) return;
        const float flsq = forward.lengthSquared();
        if (!std::isfinite(flsq) || flsq < 1e-8f) return;
        const Vec3 f = forward / std::sqrt(flsq);
        Vec3 r = f.cross(upDir);
        if (!std::isfinite(r.x) || !std::isfinite(r.y) || !std::isfinite(r.z) || r.lengthSquared() < 1e-8f)
        {
            const Vec3 alt = (std::fabs(f.y) < 0.9f) ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(0.0f, 0.0f, 1.0f);
            r = f.cross(alt);
        }
        r = r.normalized();
        const Vec3 u = r.cross(f).normalized();

        position[0] = pos.x; position[1] = pos.y; position[2] = pos.z;
        front[0] = f.x; front[1] = f.y; front[2] = f.z;
        right[0] = r.x; right[1] = r.y; right[2] = r.z;
        up[0] = u.x;    up[1] = u.y;    up[2] = u.z;
        pitch = std::clamp(toDegrees(std::asin(std::clamp(f.y, -1.0f, 1.0f))), -89.0f, 89.0f);
        yaw = toDegrees(std::atan2(f.z, f.x));
        syncPivotFromPosition();
        updateViewMatrix();
    }

    void Camera::setMovementSpeed(float speed)
    {
        movementSpeed = std::clamp(speed, 0.5f, 50.0f);
    }

    void Camera::setProjectionMode(ProjectionMode mode) noexcept
    {
        projectionMode = mode;
    }

    ProjectionMode Camera::getProjectionMode() const noexcept
    {
        return projectionMode;
    }

    void Camera::setOrthoSize(float size) noexcept
    {
        orthoSize = std::clamp(size, 1.0f, 100.0f);
    }

    float Camera::getOrthoSize() const noexcept
    {
        return orthoSize;
    }

    void Camera::updateVectors()
    {
        const float yawRad = toRadians(yaw);
        const float pitchRad = toRadians(pitch);

        const Vec3 f = Vec3(
            std::cos(yawRad) * std::cos(pitchRad),
            std::sin(pitchRad),
            std::sin(yawRad) * std::cos(pitchRad)
        ).normalized();

        const Vec3 wUp(worldUp[0], worldUp[1], worldUp[2]);
        const Vec3 r = f.cross(wUp).normalized();
        const Vec3 u = r.cross(f).normalized();

        front[0] = f.x; front[1] = f.y; front[2] = f.z;
        right[0] = r.x; right[1] = r.y; right[2] = r.z;
        up[0] = u.x;    up[1] = u.y;    up[2] = u.z;
    }

    void Camera::updatePositionFromPivot()
    {
        position[0] = pivot[0] - front[0] * orbitDistance;
        position[1] = pivot[1] - front[1] * orbitDistance;
        position[2] = pivot[2] - front[2] * orbitDistance;
    }

    void Camera::syncPivotFromPosition()
    {
        pivot[0] = position[0] + front[0] * orbitDistance;
        pivot[1] = position[1] + front[1] * orbitDistance;
        pivot[2] = position[2] + front[2] * orbitDistance;
    }

    void Camera::updateViewMatrix()
    {
        const Vec3 pos(position[0], position[1], position[2]);
        const Vec3 f(front[0], front[1], front[2]);
        const Vec3 r(right[0], right[1], right[2]);
        const Vec3 u(up[0], up[1], up[2]);

        viewMatrix[0] = r.x;
        viewMatrix[1] = u.x;
        viewMatrix[2] = -f.x;
        viewMatrix[3] = 0.0f;

        viewMatrix[4] = r.y;
        viewMatrix[5] = u.y;
        viewMatrix[6] = -f.y;
        viewMatrix[7] = 0.0f;

        viewMatrix[8] = r.z;
        viewMatrix[9] = u.z;
        viewMatrix[10] = -f.z;
        viewMatrix[11] = 0.0f;

        viewMatrix[12] = -r.dot(pos);
        viewMatrix[13] = -u.dot(pos);
        viewMatrix[14] = f.dot(pos);
        viewMatrix[15] = 1.0f;
    }

    const float* Camera::getViewMatrix() const { return viewMatrix; }
    const float* Camera::getPosition() const { return position; }
    const float* Camera::getFront() const { return front; }
    const float* Camera::getUp() const { return up; }
    const float* Camera::getRight() const { return right; }
    float Camera::getYaw() const { return yaw; }
    float Camera::getPitch() const { return pitch; }
    float Camera::getZoom() const { return zoom; }
    float Camera::getMovementSpeed() const { return movementSpeed; }
}
