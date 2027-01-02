/**
 * @file ViewportInteraction.hpp
 * @brief Viewport ray picking, rectangle bounds, snap settings, and gizmo basis helpers.
 */
#pragma once

#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Renderer.hpp"
#include "horizon/Scene/World.hpp"

#include <array>
#include <cstdint>

namespace horizon
{
    // Strict priority state machine governing viewport input (v0.32+).
    // Priority order: Active Gizmo Drag > Camera Orbit/Pan > Object Selection > Editor UI.
    /// @brief Public enumeration ViewportInteractionMode declared in ViewportInteraction.hpp.
    enum class ViewportInteractionMode
    {
        Idle = 0,
        GizmoDrag,
        CameraOrbit,
        CameraPan,
        ObjectPick
    };

    /// @brief Public struct ViewportRect declared in ViewportInteraction.hpp.
    struct ViewportRect
    {
        float x = 0.0f;
        float y = 0.0f;
        float width = 1.0f;
        float height = 1.0f;
    };

    /// @brief Public struct ViewportSnapSettings declared in ViewportInteraction.hpp.
    struct ViewportSnapSettings
    {
        bool enabled = false;
        float translation = 0.5f;
        float rotationDegrees = 15.0f;
        float scale = 0.1f;
    };

    /// @brief Public struct ScreenPoint declared in ViewportInteraction.hpp.
    struct ScreenPoint
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    /// @brief Public struct PickResult declared in ViewportInteraction.hpp.
    struct PickResult
    {
        std::uint64_t objectId = 0;
        float distance = 0.0f;
        Vec3 point;

        bool hit() const noexcept { return objectId != 0; }
    };

    /// @brief Public struct GizmoBasis declared in ViewportInteraction.hpp.
    struct GizmoBasis
    {
        std::array<Vec3, 3> axes{ Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1) };
        float scale = 1.0f;
    };

    /// @brief Public class ViewportInteraction declared in ViewportInteraction.hpp.
    class ViewportInteraction
    {
    public:
        static constexpr int kRotateRingSegments = 48;
        static constexpr float kMinScaleValue = 0.05f;

        // Exact 4x4 matrix inversion (Gauss-Jordan with partial pivoting).
        static bool invertMat4(const Mat4& m, Mat4& outInverse) noexcept;

        // Computes viewport-relative NDC ray using the active camera & projection.
        static bool screenPointToRay(
            float mouseX,
            float mouseY,
            const ViewportRect& vp,
            const Mat4& viewProj,
            Ray& outRay
        ) noexcept;

        // Projects a world-space point into viewport screen pixels.
        static bool projectWorldToScreen(
            const Vec3& worldPt,
            const Mat4& viewProj,
            const ViewportRect& vp,
            ScreenPoint& outScreen
        ) noexcept;

        // Exact distance-adaptive gizmo world scale (keeps handles consistent on screen).
        static float computeGizmoScale(
            const Camera& camera,
            const Vec3& objectWorldPos
        ) noexcept;

        // Returns orthogonalized world- or local-space gizmo axes.
        static GizmoBasis computeGizmoBasis(
            const Mat4& worldModel,
            GizmoSpace space,
            float gizmoScale
        ) noexcept;

        // Ray-casts actual scene mesh triangles (with transformed-AABB broadphase)
        // plus small selection spheres for meshless lights. Ignores dead/hidden entities.
        static PickResult pickObject(
            const World& world,
            const Ray& ray
        );

        // Computes a bounding center & radius for focusing camera on one object or entire scene.
        static bool computeObjectFocusBounds(
            const World& world,
            std::uint64_t objectId,
            Vec3& outCenter,
            float& outRadius
        );

        static bool computeSceneFocusBounds(
            const World& world,
            Vec3& outCenter,
            float& outRadius
        );

        // Hit-tests active gizmo handles (Move arrows, Rotate 3D rings, Scale cubes + center Uniform).
        static GizmoAxis hitTestGizmo(
            GizmoMode mode,
            const Vec3& center,
            const GizmoBasis& basis,
            const Mat4& viewProj,
            const ViewportRect& vp,
            float mouseX,
            float mouseY
        ) noexcept;

        // Snapping helpers.
        static float snapValue(float value, float increment) noexcept;
        static Vec3 applyMove(
            const Vec3& startPos,
            const Vec3& axis,
            float deltaWorldUnits,
            const ViewportSnapSettings& snap
        ) noexcept;

        static Vec3 applyRotate(
            const Vec3& startRotDeg,
            const Vec3& worldAxis,
            GizmoAxis axisId,
            GizmoSpace space,
            float deltaDegrees,
            const ViewportSnapSettings& snap
        ) noexcept;

        static Vec3 applyScale(
            const Vec3& startScale,
            GizmoAxis axisId,
            float scaleDelta,
            bool forceUniform,
            const ViewportSnapSettings& snap
        ) noexcept;

        // Computes signed rotation angle delta around an axis on screen based on drag tangent.
        static float computeRotationDeltaDegrees(
            const Vec3& center,
            const Vec3& axis,
            float gizmoScale,
            const Mat4& viewProj,
            const ViewportRect& vp,
            float startMouseX,
            float startMouseY,
            float curMouseX,
            float curMouseY
        ) noexcept;

        // Interaction priority state machine decision helper.
        static ViewportInteractionMode evaluateInteractionStart(
            ViewportInteractionMode currentMode,
            bool uiWantsMouse,
            bool viewportHovered,
            bool rmbPressed,
            bool mmbPressed,
            bool lmbClicked,
            bool hitGizmo
        ) noexcept;
    };
}
