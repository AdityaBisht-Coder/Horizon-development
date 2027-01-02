/**
 * @file Camera.hpp
 * @brief Perspective/orthographic camera with orbit, pan, zoom, bounds focus, and explicit basis support.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <string>

namespace horizon
{
    /// @brief Relative movement directions consumed by Camera::processKeyboard().
    enum class CameraDirection
    {
        Forward,  ///< Move along the camera forward vector.
        Backward, ///< Move opposite the camera forward vector.
        Left,     ///< Strafe left along the camera right vector.
        Right,    ///< Strafe right along the camera right vector.
        Up,       ///< Move along world/camera up.
        Down      ///< Move opposite world/camera up.
    };

    /// @brief Supported camera projection modes.
    enum class ProjectionMode
    {
        Perspective, ///< Standard perspective foreshortening projection.
        Orthographic ///< Parallel orthographic projection.
    };

    /// @brief Interactive 3D scene and editor viewport camera.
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

        // Editor viewport orbit / pan / zoom / focus controls (v0.32+).
        void orbit(float deltaX, float deltaY);
        void pan(float deltaX, float deltaY);
        void zoomToPivot(float scrollDelta);
        void focusOnBounds(const Vec3& center, float boundsRadius);
        void resetSceneView();

        void setPivot(const Vec3& newPivot);
        Vec3 getPivot() const noexcept;
        void setOrbitDistance(float distance);
        float getOrbitDistance() const noexcept;
        void setZoomLimits(float minDist, float maxDist) noexcept;
        float getMinZoomDistance() const noexcept;
        float getMaxZoomDistance() const noexcept;
        void setZoomSensitivity(float sensitivity) noexcept;
        float getZoomSensitivity() const noexcept;
        void setOrbitSensitivity(float sensitivity) noexcept;
        void setPanSensitivity(float sensitivity) noexcept;

        // Builds exact view/projection matrix for a given viewport aspect ratio.
        Mat4 getViewMatrixMat4() const noexcept;
        Mat4 getProjectionMatrix(float aspectRatio, float nearPlane, float farPlane) const noexcept;

        void setPosition(float x, float y, float z);
        void setYawPitch(float newYaw, float newPitch);
        void setZoom(float newZoom);
        void lookAt(float targetX, float targetY, float targetZ);
        // Directly applies an explicit orthonormal camera basis (supports vehicle pitch/yaw/roll in Interior mode).
        void setBasis(const Vec3& pos, const Vec3& forward, const Vec3& upDir) noexcept;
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
        void updatePositionFromPivot();
        void syncPivotFromPosition();
        void updateViewMatrix();

        float position[3];
        float pivot[3];
        float front[3];
        float up[3];
        float right[3];
        float worldUp[3];

        float yaw;
        float pitch;

        float orbitDistance = 7.0f;
        float minZoomDistance = 1.0f;
        float maxZoomDistance = 120.0f;
        float orbitSensitivity = 0.25f;
        float panSensitivity = 0.0018f;
        float zoomSensitivity = 0.14f;

        float movementSpeed;
        float mouseSensitivity;
        float zoom;
        float orthoSize = 10.0f;
        ProjectionMode projectionMode = ProjectionMode::Perspective;

        float viewMatrix[16];
    };
}
