/**
 * @file VehicleCameraController.hpp
 * @brief Chase, Free, and Interior vehicle camera controller and diagnostics.
 */
#pragma once

#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Vehicle/VehicleAssetConfig.hpp"

#include <functional>

namespace horizon
{
    /// @brief Public enumeration VehicleCameraMode declared in VehicleCameraController.hpp.
    enum class VehicleCameraMode
    {
        Chase = 0,
        Free = 1,
        Interior = 2
    };

    inline constexpr const char* vehicleCameraModeToString(VehicleCameraMode mode) noexcept
    {
        switch (mode)
        {
        case VehicleCameraMode::Chase:    return "CHASE";
        case VehicleCameraMode::Free:     return "FREE";
        case VehicleCameraMode::Interior: return "INTERIOR";
        }
        return "CHASE";
    }

    /// @brief Public struct VehicleCameraInput declared in VehicleCameraController.hpp.
    struct VehicleCameraInput
    {
        // Free-camera movement axes (-1..+1).
        float moveForward = 0.0f;
        float moveRight = 0.0f;
        float moveUp = 0.0f;
        bool sprint = false;

        // Raw mouse delta (pixels) and scroll wheel delta.
        float mouseDeltaX = 0.0f;
        float mouseDeltaY = 0.0f;
        float scrollDelta = 0.0f;
        bool windowFocused = true;
    };

    /// @brief Public struct VehicleCameraDiagnostics declared in VehicleCameraController.hpp.
    struct VehicleCameraDiagnostics
    {
        VehicleCameraMode mode = VehicleCameraMode::Chase;
        Vec3 position{ 0.0f, 0.0f, 0.0f };
        Vec3 forward{ 0.0f, 0.0f, -1.0f };
        Vec3 up{ 0.0f, 1.0f, 0.0f };
        Vec3 right{ 1.0f, 0.0f, 0.0f };
        Vec3 interiorAnchorWorld{ 0.0f, 0.0f, 0.0f };
        float yawDeg = -90.0f;
        float pitchDeg = 0.0f;
        float rollDeg = 0.0f;
        float fovDeg = 50.0f;
        float freeMoveSpeed = 12.0f;
        bool inTransition = false;
        float transitionProgress = 1.0f;
        int chasePresetIndex = 0;
        bool mouseCaptured = false;
    };

    // Central vehicle camera controller with Chase, Free, and Interior modes + smooth quaternion transitions.
    // Strictly read-only with respect to Jolt physics, vehicle velocity, steering, and suspension.
    /// @brief Public class VehicleCameraController declared in VehicleCameraController.hpp.
    class VehicleCameraController
    {
    public:
        using GroundHeightFn = std::function<float(float, float)>;

        void configure(const VehicleAssetConfig& assetCfg) noexcept;
        void setGroundHeightQuery(GroundHeightFn fn) { groundHeightFn = std::move(fn); }

        // Switches mode with smooth position + quaternion slerp transition (never teleports).
        void setMode(VehicleCameraMode newMode) noexcept;
        [[nodiscard]] VehicleCameraMode getMode() const noexcept { return activeMode; }
        void cycleChasePreset() noexcept;
        [[nodiscard]] int getChasePresetIndex() const noexcept { return chasePresetIndex; }

        // Free camera tuning.
        void setFreeSpeed(float speed) noexcept;
        void setFreeFastMultiplier(float mul) noexcept;
        void setMouseSensitivity(float sens) noexcept;
        void setTransitionDuration(float sec) noexcept;
        void setFreeTransform(const Vec3& position, float yawDeg, float pitchDeg) noexcept;

        // Snaps immediately (e.g., on spawn or scene reset).
        void snapToMode(VehicleCameraMode mode, const VehicleTelemetry& telemetry) noexcept;

        // Advances camera transform, smoothing, and active transitions.
        void update(const VehicleTelemetry& telemetry, const VehicleCameraInput& input, float deltaTime) noexcept;

        // Applies orthonormal basis & FOV cleanly to Horizon's Camera class.
        void applyToCamera(Camera& cam) const noexcept;

        // Returns true while Free Camera owns WASD / Space / Ctrl so the vehicle isn't accidentally driven.
        [[nodiscard]] bool consumesVehicleInput() const noexcept { return activeMode == VehicleCameraMode::Free; }

        [[nodiscard]] const VehicleCameraDiagnostics& getDiagnostics() const noexcept { return diag; }
        [[nodiscard]] Vec3 getPosition() const noexcept { return diag.position; }
        [[nodiscard]] Vec3 getForward() const noexcept { return diag.forward; }
        [[nodiscard]] Vec3 getUp() const noexcept { return diag.up; }
        [[nodiscard]] Vec3 getRight() const noexcept { return diag.right; }
        [[nodiscard]] float getFovDeg() const noexcept { return diag.fovDeg; }
        [[nodiscard]] bool isInTransition() const noexcept { return transitioning; }

        // Public math helpers exposed for strict unit testing.
        [[nodiscard]] static Quat slerpShortest(const Quat& a, const Quat& b, float t) noexcept;
        [[nodiscard]] static Quat lookRotation(const Vec3& forward, const Vec3& upHint) noexcept;

    private:
        struct CamPose
        {
            Vec3 position{ 0.0f, 2.0f, 6.0f };
            Quat orientation{};
            float fovDeg = 50.0f;
        };

        [[nodiscard]] CamPose evaluateChaseTarget(const VehicleTelemetry& t) const noexcept;
        [[nodiscard]] CamPose evaluateFreeTarget() const noexcept;
        [[nodiscard]] CamPose evaluateInteriorTarget(const VehicleTelemetry& t) const noexcept;
        [[nodiscard]] CamPose evaluateTargetForMode(VehicleCameraMode m, const VehicleTelemetry& t) const noexcept;
        void storeDiagnosticsFromPose(const CamPose& pose, const VehicleTelemetry& t) noexcept;

        VehicleCameraMode activeMode = VehicleCameraMode::Chase;
        int chasePresetIndex = 0;

        // Vehicle-relative anchors (loaded from VehicleAssetConfig).
        Vec3 chaseOffsetLocal{ 0.0f, 2.15f, 6.60f };
        Vec3 chaseLookLocal{ 0.0f, 1.10f, -6.00f };
        float chaseFovDeg = 50.0f;
        Vec3 interiorEyeLocal{ -0.350f, 1.015f, 0.140f };
        Vec3 interiorLookLocal{ -0.350f, 0.895f, -4.000f };
        float interiorFovDeg = 62.0f;

        // Smoothed chase state (prevents jitter on bumps/steers).
        Vec3 smoothedChasePos{ 0.0f, 2.4f, 6.6f };
        bool chaseInitialized = false;

        // Persistent Free Camera state (preserved across mode switches!).
        Vec3 freePosition{ 0.0f, 2.8f, 7.5f };
        float freeYawDeg = -90.0f;   // -90 deg = looking toward -Z
        float freePitchDeg = -10.0f;
        float freeMoveSpeed = 12.0f;
        float freeFastMultiplier = 3.2f;
        float freeFovDeg = 55.0f;
        float mouseSensitivity = 0.14f;

        // Transition state.
        bool transitioning = false;
        float transitionElapsed = 0.0f;
        float transitionDuration = 0.42f;
        CamPose transitionStart{};
        CamPose currentPose{};
        bool poseInitialized = false;

        GroundHeightFn groundHeightFn;
        VehicleCameraDiagnostics diag{};
    };
}
