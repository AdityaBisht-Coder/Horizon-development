/**
 * @file VehicleHUD.hpp
 * @brief Classic analog instrument cluster and telemetry HUD configuration.
 */
#pragma once

#include "horizon/Camera/VehicleCameraController.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace horizon
{
    class AssetManager;
    class World;
    struct VehicleVisualInstance;
    struct TextureData;

    // Configurable ranges, needle dynamics, and interior dial styling (no scattered magic numbers).
    /// @brief Public struct VehicleHUDConfig declared in VehicleHUD.hpp.
    struct VehicleHUDConfig
    {
        float maxSpeedKmh = 240.0f;
        float speedMajorStepKmh = 20.0f;
        float speedMinorStepKmh = 10.0f;

        float maxRpm = 8000.0f;
        float redlineRpm = 7200.0f;
        float idleRpm = 900.0f;

        // Dial arc angle measured clockwise from straight UP (0 deg).
        // -135 deg = bottom-left (0), 0 deg = top (mid), +135 deg = bottom-right (max).
        float sweepStartDeg = -135.0f;
        float sweepEndDeg = 135.0f;

        // Frame-rate-independent exponential smoothing rates (Hz).
        float speedNeedleResponseHz = 12.0f;
        float rpmNeedleResponseHz = 16.0f;

        // World-space interior dashboard dial texture configuration.
        int interiorDialTextureSize = 512;
        bool preserveNativeDials = false;    // True keeps GLB's embedded dial face textures & backlights them
        bool flipInteriorDialU = true;       // V0.5 Dial_* meshes have u=1 on left (-X); V0.6 uses standard u=0 left
        float needleZeroRotZDeg = 135.0f;    // Local +Z rotation corresponding to 0 on the dial (V0.5=135, V0.6=0)
        bool enableInteriorEmissive = true;
        float interiorDialEmissiveIntensity = 0.62f;
        float interiorNeedleEmissiveIntensity = 0.72f;

        void sanitize() noexcept;
    };

    // Real vehicle lighting tell-tale states (forwarded from VehicleLightingController).
    /// @brief Public struct VehicleHUDLightingInputs declared in VehicleHUD.hpp.
    struct VehicleHUDLightingInputs
    {
        bool headlightsOn = false;
        bool highBeamOn = false;
        bool leftIndicatorOn = false;
        bool rightIndicatorOn = false;
        bool hazardsOn = false;
        bool blinkPhaseOn = false;
    };

    // Authoritative, camera-independent vehicle instrument snapshot collected once per frame.
    /// @brief Public struct VehicleInstrumentData declared in VehicleHUD.hpp.
    struct VehicleInstrumentData
    {
        float speedKmhMagnitude = 0.0f;      // Always >= 0 (from authoritative t.speedKmh / signed velocity)
        float signedSpeedKmh = 0.0f;         // Positive forward, negative reversing (from t.forwardSpeedMs * 3.6)
        float engineRpm = 0.0f;              // Authoritative Jolt/Horizon engine RPM (0 when engine off)
        int currentGear = 1;                 // -1=R, 0=N, 1..N=Forward (P not supported by physics transmission)
        char gearLabel[4] = { '1', '\0', '\0', '\0' };
        float throttle = 0.0f;
        float brake = 0.0f;
        bool handbrakeActive = false;
        bool brakeActive = false;
        bool absActive = false;              // True iff any wheel reports real ws.absActive
        bool engineRunning = true;
        bool isReversing = false;
        bool inRedline = false;
        bool hasParkGear = false;            // Explicitly false (Jolt transmission exposes R/N/1..N only)
        bool hasFaultTelemetry = false;      // Explicitly false (no check-engine fault simulation exists)
        VehicleHUDLightingInputs lights{};
    };

    // Smoothed needle animation state shared across Chase, Free, and Interior cameras.
    // Never resets on camera-mode switch.
    /// @brief Public struct VehicleGaugeState declared in VehicleHUD.hpp.
    struct VehicleGaugeState
    {
        float speedDisplayKmh = 0.0f;
        float speedNormalized = 0.0f;        // [0..1]
        float speedNeedleAngleDeg = -135.0f; // Screen-space CW angle from straight UP (-135..+135)
        float speedWorldRotZDeg = 135.0f;    // V0.5 3D needle +Z CCW angle (+135..-135)

        float rpmDisplay = 0.0f;
        float rpmNormalized = 0.0f;          // [0..1]
        float rpmNeedleAngleDeg = -135.0f;
        float rpmWorldRotZDeg = 135.0f;

        bool initialized = false;
    };

    /// @brief Public struct InteriorDashboardStatus declared in VehicleHUD.hpp.
    struct InteriorDashboardStatus
    {
        bool speedoDialBound = false;
        bool tachoDialBound = false;
        bool speedoNeedleBound = false;
        bool tachoNeedleBound = false;
        bool fuelNeedleParked = false;
        bool tempNeedleParked = false;
        bool ready() const noexcept { return speedoDialBound && tachoDialBound && speedoNeedleBound && tachoNeedleBound; }
    };

    // Modular classic sports-car HUD & instrument cluster controller.
    // Pure C++20 core (zero GL/ImGui headers) so unit tests run headlessly.
    /// @brief Public class VehicleHUD declared in VehicleHUD.hpp.
    class VehicleHUD
    {
    public:
        static constexpr const char* kSpeedoDialTexKey = "horizon_hud_dial_speedometer";
        static constexpr const char* kTachoDialTexKey = "horizon_hud_dial_tachometer";

        VehicleHUD();

        void configure(const VehicleHUDConfig& cfg) noexcept;
        void configureFromVehicle(const VehicleConfig& physCfg) noexcept;
        const VehicleHUDConfig& getConfig() const noexcept { return config; }

        // Resets smoothed gauge needles immediately (e.g. on vehicle reset [R]).
        void reset() noexcept;

        // Collects authoritative telemetry & advances frame-rate-independent needle interpolation.
        // Shared across ALL camera modes; never resets when switching cameras.
        void update(
            const VehicleTelemetry& telemetry,
            bool engineRunning,
            const VehicleHUDLightingInputs& lights,
            float dt
        ) noexcept;

        // Snaps needles immediately to current instrument data (useful for deterministic validation shots).
        void snapNeedlesToTarget() noexcept;

        [[nodiscard]] const VehicleInstrumentData& getData() const noexcept { return data; }
        [[nodiscard]] const VehicleGaugeState& getGaugeState() const noexcept { return gauge; }
        [[nodiscard]] const InteriorDashboardStatus& getDashboardStatus() const noexcept { return dashStatus; }

        // Pure CPU helper: builds a high-resolution RGBA8 classic sports-car dial face texture.
        [[nodiscard]] std::shared_ptr<TextureData> generateSpeedometerTexture() const;
        [[nodiscard]] std::shared_ptr<TextureData> generateTachometerTexture() const;

        // Registers procedural dial textures once at startup and binds them to V0.5 dashboard meshes
        // without modifying the original GLB file on disk.
        InteriorDashboardStatus installInteriorDashboard(
            AssetManager& assets,
            World& world,
            const VehicleVisualInstance& visualInst
        );

        // Drives actual V0.5 3D speedometer & tachometer needles from the shared smoothed gauge state.
        // Zero allocations, zero string lookups.
        void syncInteriorNeedles(World& world, const VehicleVisualInstance& visualInst) const noexcept;

        // Pure math helper converting normalized [0..1] to screen CW angle and V0.5 3D +Z CCW angle.
        [[nodiscard]] float normalizedToScreenAngleDeg(float norm01) const noexcept;
        [[nodiscard]] float normalizedToWorldRotZDeg(float norm01) const noexcept;

    private:
        void collectTelemetry(
            const VehicleTelemetry& telemetry,
            bool engineRunning,
            const VehicleHUDLightingInputs& lights
        ) noexcept;
        void updateNeedles(float dt) noexcept;

        VehicleHUDConfig config{};
        VehicleInstrumentData data{};
        VehicleGaugeState gauge{};
        InteriorDashboardStatus dashStatus{};
    };

    // Screen-space classic sports-car ImGui renderer (implemented in src/UI/VehicleHudImGui.cpp).
    // - Chase / Free modes: complete screen-space analog speedometer, tachometer, gear, digital readouts & tell-tales.
    // - Interior mode: compact supporting gear/warning/lighting strip ONLY (NO duplicate speedometer or tachometer).
    /// @brief Public class VehicleHudRenderer declared in VehicleHUD.hpp.
    class VehicleHudRenderer
    {
    public:
        static void renderScreenSpace(
            const VehicleHUD& hud,
            VehicleCameraMode cameraMode,
            float viewportWidth,
            float viewportHeight,
            bool visible = true
        );
    };
}
