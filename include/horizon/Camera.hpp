#pragma once

#include <string>

namespace horizon
{
    enum class CameraDirection
    {
        Forward,
        Backward,
        Left,
        Right,
        Up,
        Down
    };

    enum class ProjectionMode
    {
        Perspective,
        Orthographic
    };

    class Camera
    {
    public:
        Camera();

        void processKeyboard(
            CameraDirection direction,
            float deltaTime
        );

        void processMouseMovement(
            float xOffset,
            float yOffset,
            bool constrainPitch = true
        );

        void processMouseScroll(float yOffset);

        void setPosition(float x, float y, float z);
        void setYawPitch(float newYaw, float newPitch);
        void setZoom(float newZoom);
        void lookAt(float targetX, float targetY, float targetZ);
        void setMovementSpeed(float speed);
        void setProjectionMode(ProjectionMode mode) noexcept;
        ProjectionMode getProjectionMode() const noexcept;
        void setOrthoSize(float size) noexcept;
        float getOrthoSize() const noexcept;

        const float* getViewMatrix() const;
        const float* getPosition() const;
        const float* getFront() const;
        const float* getUp() const;
        const float* getRight() const;

        float getYaw() const;
        float getPitch() const;
        float getZoom() const;
        float getMovementSpeed() const;

    private:
        void updateVectors();
        void updateViewMatrix();

        float position[3];
        float front[3];
        float up[3];
        float right[3];
        float worldUp[3];

        float yaw;
        float pitch;

        float movementSpeed;
        float mouseSensitivity;
        float zoom;
        float orthoSize = 10.0f;
        ProjectionMode projectionMode = ProjectionMode::Perspective;

        float viewMatrix[16];
    };
}
