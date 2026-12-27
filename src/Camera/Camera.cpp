#include "horizon/Camera.hpp"

#include "horizon/Core/Math.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    Camera::Camera()
        : position{ 0.0f, 2.2f, 6.5f },
          front{ 0.0f, 0.0f, -1.0f },
          up{ 0.0f, 1.0f, 0.0f },
          right{ 1.0f, 0.0f, 0.0f },
          worldUp{ 0.0f, 1.0f, 0.0f },
          yaw(-90.0f),
          pitch(-14.0f),
          movementSpeed(6.0f),
          mouseSensitivity(0.12f),
          zoom(45.0f),
          viewMatrix{}
    {
        updateVectors();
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
        updateViewMatrix();
    }

    void Camera::processMouseScroll(float yOffset)
    {
        zoom -= yOffset * 2.0f;
        zoom = std::clamp(zoom, 10.0f, 90.0f);
    }

    void Camera::setPosition(float x, float y, float z)
    {
        position[0] = x;
        position[1] = y;
        position[2] = z;
        updateViewMatrix();
    }

    void Camera::setYawPitch(float newYaw, float newPitch)
    {
        yaw = newYaw;
        pitch = std::clamp(newPitch, -89.0f, 89.0f);
        updateVectors();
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
        ).normalized();

        if (dir.lengthSquared() <= 1e-6f)
        {
            return;
        }

        pitch = std::clamp(toDegrees(std::asin(std::clamp(dir.y, -1.0f, 1.0f))), -89.0f, 89.0f);
        yaw = toDegrees(std::atan2(dir.z, dir.x));
        updateVectors();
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

    const float* Camera::getViewMatrix() const
    {
        return viewMatrix;
    }

    const float* Camera::getPosition() const
    {
        return position;
    }

    const float* Camera::getFront() const
    {
        return front;
    }

    const float* Camera::getUp() const
    {
        return up;
    }

    const float* Camera::getRight() const
    {
        return right;
    }

    float Camera::getYaw() const
    {
        return yaw;
    }

    float Camera::getPitch() const
    {
        return pitch;
    }

    float Camera::getZoom() const
    {
        return zoom;
    }

    float Camera::getMovementSpeed() const
    {
        return movementSpeed;
    }
}
