/**
 * @file VehicleAnimation.hpp
 * @brief Reusable node-based vehicle rig bindings, motion modes, and indicator states.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Animation/AnimationSystem.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace horizon
{
    class World;

    /// @brief Public enumeration VehicleMotionMode declared in VehicleAnimation.hpp.
    enum class VehicleMotionMode : std::int32_t
    {
        Rotate = 0,
        Translate = 1
    };

    /// @brief Public enumeration VehicleIndicatorState declared in VehicleAnimation.hpp.
    enum class VehicleIndicatorState : std::int32_t
    {
        Off = 0,
        Left = 1,
        Right = 2,
        Hazard = 3
    };

    // Generic, node-name-driven binding for a single animated vehicle sub-part.
    // Never modifies mesh geometry and never assumes the model origin is the hinge pivot.
    /// @brief Public struct VehiclePartBinding declared in VehicleAnimation.hpp.
    struct VehiclePartBinding
    {
        std::string nodeName;
        VehicleMotionMode mode = VehicleMotionMode::Rotate;
        Vec3 localAxis = Vec3(0.0f, 1.0f, 0.0f);
        Vec3 pivotOffsetLocal = Vec3(0.0f, 0.0f, 0.0f); // Optional hinge offset from node origin
        float minValue = -45.0f;    // Degrees (Rotate) or meters (Translate)
        float maxValue = 45.0f;     // Degrees (Rotate) or meters (Translate)
        float neutralValue = 0.0f;  // Rest offset in degrees or meters
        float speed = 10.0f;        // Exponential rate (1/s) or linear speed (units/s)
        float inputScale = 1.0f;    // Scale applied before clamping
        bool useExponentialSmoothing = true;
        bool invert = false;

        [[nodiscard]] bool isConfigured() const noexcept { return !nodeName.empty(); }
        bool sanitize(std::vector<std::string>* outWarnings = nullptr, const char* label = nullptr) noexcept;
    };

    /// @brief Public struct VehicleLightBinding declared in VehicleAnimation.hpp.
    struct VehicleLightBinding
    {
        std::string nodeName;
        Vec3 onColor = Vec3(1.0f, 0.95f, 0.85f);
        float onIntensity = 2.0f;
        float offIntensity = 0.0f;
        bool toggleVisibility = false;

        [[nodiscard]] bool isConfigured() const noexcept { return !nodeName.empty(); }
    };

    // Reusable, data-driven vehicle visual animation configuration (.hvanim).
    // Lives outside engine core so any GLB naming convention can be wired up via config.
    /// @brief Public struct VehicleAnimationConfig declared in VehicleAnimation.hpp.
    struct VehicleAnimationConfig
    {
        std::int32_t formatVersion = 1;
        std::string profileName = "GenericVehicle";
        float wheelRadius = 0.33f;
        float maxSteerAngleDeg = 30.0f;
        float maxSpeedKmh = 240.0f;
        float maxEngineRpm = 8000.0f;
        float indicatorBlinkHz = 1.8f;
        float wiperSweepHz = 0.85f;

        VehiclePartBinding steeringWheel;
        std::array<VehiclePartBinding, 4> wheelSteering{}; // [0]=FL, [1]=FR, [2]=RL, [3]=RR
        std::array<VehiclePartBinding, 4> wheelSpin{};
        std::array<VehiclePartBinding, 4> suspension{};
        std::array<VehiclePartBinding, 4> brakeCaliper{};

        VehiclePartBinding leftDoor;
        VehiclePartBinding rightDoor;
        VehiclePartBinding bonnet;
        VehiclePartBinding boot;

        VehiclePartBinding acceleratorPedal;
        VehiclePartBinding brakePedal;
        VehiclePartBinding clutchPedal;
        VehiclePartBinding gearLever;
        // Gear angles indexed as [0]=Reverse, [1]=Neutral, [2..N]=Forward gears
        std::vector<float> gearAnglesDeg = { -16.0f, 0.0f, 12.0f, -12.0f, 12.0f, -12.0f, 12.0f, -12.0f };

        VehiclePartBinding speedometerNeedle;
        VehiclePartBinding tachometerNeedle;
        VehiclePartBinding fuelNeedle;
        VehiclePartBinding tempNeedle;

        VehiclePartBinding leftWiper;
        VehiclePartBinding rightWiper;

        std::vector<VehicleLightBinding> headlights;
        std::vector<VehicleLightBinding> brakeLights;
        std::vector<VehicleLightBinding> reverseLights;
        std::vector<VehicleLightBinding> leftIndicators;
        std::vector<VehicleLightBinding> rightIndicators;

        bool sanitize(std::vector<std::string>* outWarnings = nullptr) noexcept;
        [[nodiscard]] bool saveToFile(const std::string& path, std::string* outError = nullptr) const;
        [[nodiscard]] bool loadFromFile(const std::string& path, std::string* outError = nullptr, std::vector<std::string>* outWarnings = nullptr);

        [[nodiscard]] static VehicleAnimationConfig defaultGenericConfig();
        [[nodiscard]] static VehicleAnimationConfig valiantGtV05Preset();
    };

    // Simulation-agnostic animation parameter block consumed by VehicleAnimationController.
    // Never computes physics; fed from VehiclePhysics, Jolt, AI, replay, or scripts.
    /// @brief Public struct VehicleAnimationState declared in VehicleAnimation.hpp.
    struct VehicleAnimationState
    {
        float steeringInput = 0.0f;         // -1 (left) to +1 (right)
        float throttleInput = 0.0f;         // 0 to 1
        float brakeInput = 0.0f;            // 0 to 1
        float clutchInput = 0.0f;           // 0 to 1
        float vehicleSpeedKmh = 0.0f;       // >= 0
        float engineRpm = 0.0f;             // >= 0
        std::int32_t gear = 1;              // 0=R, 1=N, 2..N=forward gears
        float fuelLevel = 1.0f;             // 0 to 1
        float engineTemp = 0.5f;            // 0 to 1

        std::array<float, 4> wheelAngularVelocity{};  // rad/s
        std::array<float, 4> wheelSteerDeg{};         // optional direct angle (deg)
        std::array<float, 4> wheelSpinAngleDeg{};     // optional direct cumulative spin (deg)
        std::array<float, 4> suspensionCompression{}; // meters upward from rest
        bool useDirectWheelSteerDeg = false;
        bool useDirectWheelSpinDeg = false;

        float leftDoorTarget = 0.0f;        // 0 closed .. 1 open
        float rightDoorTarget = 0.0f;       // 0 closed .. 1 open
        float bonnetTarget = 0.0f;          // 0 closed .. 1 open
        float bootTarget = 0.0f;            // 0 closed .. 1 open
        bool wipersActive = false;

        bool headlightState = false;
        bool brakeLightState = false;
        bool reverseLightState = false;
        VehicleIndicatorState indicatorState = VehicleIndicatorState::Off;

        // Convenience adapter from existing Horizon/Jolt ABI v4 telemetry POD.
        void applyFromTelemetry(const ScriptVehicleTelemetry& telemetry) noexcept;
    };

    /// @brief Public struct VehicleBindingReport declared in VehicleAnimation.hpp.
    struct VehicleBindingReport
    {
        std::uint64_t rootEntityId = 0;
        std::size_t boundPartCount = 0;
        std::size_t boundLightCount = 0;
        std::size_t missingOptionalCount = 0;
        std::size_t invalidConfigCount = 0;
        std::vector<std::string> missingNodeNames;
        std::vector<std::string> warnings;

        [[nodiscard]] bool hasRoot() const noexcept { return rootEntityId != 0; }
    };

    // High-performance, allocation-free-per-frame procedural vehicle animation controller.
    // Rest-pose anchored: zero accumulated transform drift across any frame rate or loop count.
    /// @brief Public class VehicleAnimationController declared in VehicleAnimation.hpp.
    class VehicleAnimationController
    {
    public:
        bool bind(World& world, std::uint64_t rootEntityId, const VehicleAnimationConfig& config);
        void unbind() noexcept;
        void resetToRestPose(World& world) noexcept;

        // Frame-rate-independent update with zero heap allocations.
        void update(World& world, float deltaTime) noexcept;

        [[nodiscard]] bool isBound() const noexcept { return bound && rootId != 0; }
        [[nodiscard]] const VehicleBindingReport& getBindingReport() const noexcept { return report; }
        [[nodiscard]] const VehicleAnimationConfig& getConfig() const noexcept { return activeConfig; }
        [[nodiscard]] const VehicleAnimationState& getState() const noexcept { return state; }
        [[nodiscard]] VehicleAnimationState& getState() noexcept { return state; }
        [[nodiscard]] float getLastUpdateCpuUs() const noexcept { return lastUpdateCpuUs; }

        void setLeftDoorOpen(bool open) noexcept { state.leftDoorTarget = open ? 1.0f : 0.0f; }
        void setRightDoorOpen(bool open) noexcept { state.rightDoorTarget = open ? 1.0f : 0.0f; }
        void setBonnetOpen(bool open) noexcept { state.bonnetTarget = open ? 1.0f : 0.0f; }
        void setBootOpen(bool open) noexcept { state.bootTarget = open ? 1.0f : 0.0f; }
        void setHeadlights(bool on) noexcept { state.headlightState = on; }
        void setIndicators(VehicleIndicatorState mode) noexcept { state.indicatorState = mode; }
        void setWipers(bool active) noexcept { state.wipersActive = active; }

    private:
        struct ResolvedPart
        {
            std::uint64_t entityId = 0;
            Vec3 restPosition{};
            Vec3 restRotationDeg{};
            Quat restRotationQuat{};
            VehiclePartBinding binding{};
            float currentValue = 0.0f;
            float wheelAngleDeg = 0.0f;
            bool valid = false;
        };

        struct ResolvedLight
        {
            std::uint64_t entityId = 0;
            VehicleLightBinding binding{};
            bool lastActive = false;
            bool initialized = false;
            bool valid = false;
        };

        ResolvedPart resolvePart(
            const std::vector<std::uint64_t>& subtreeIds,
            World& world,
            const VehiclePartBinding& binding,
            bool trackMissing
        );
        void resolveLights(
            const std::vector<std::uint64_t>& subtreeIds,
            World& world,
            const std::vector<VehicleLightBinding>& src,
            std::vector<ResolvedLight>& dst
        );

        static void applyPartTransform(World& world, ResolvedPart& part, float value) noexcept;
        static float stepScalar(float current, float target, float speed, bool expSmooth, float dt) noexcept;
        static void applyLightGroup(World& world, std::vector<ResolvedLight>& group, bool active) noexcept;

        std::uint64_t rootId = 0;
        std::uint64_t boundWorldRevision = 0;
        bool bound = false;
        float elapsedAnimTime = 0.0f;
        float wiperPhase = 0.0f;
        float lastUpdateCpuUs = 0.0f;

        VehicleAnimationConfig activeConfig{};
        VehicleAnimationState state{};
        VehicleBindingReport report{};

        ResolvedPart steeringWheel{};
        std::array<ResolvedPart, 4> wheelSteering{};
        std::array<ResolvedPart, 4> wheelSpin{};
        std::array<ResolvedPart, 4> suspension{};
        std::array<ResolvedPart, 4> brakeCaliper{};

        ResolvedPart leftDoor{};
        ResolvedPart rightDoor{};
        ResolvedPart bonnet{};
        ResolvedPart boot{};

        ResolvedPart acceleratorPedal{};
        ResolvedPart brakePedal{};
        ResolvedPart clutchPedal{};
        ResolvedPart gearLever{};

        ResolvedPart speedometerNeedle{};
        ResolvedPart tachometerNeedle{};
        ResolvedPart fuelNeedle{};
        ResolvedPart tempNeedle{};

        ResolvedPart leftWiper{};
        ResolvedPart rightWiper{};

        std::vector<ResolvedLight> headlights;
        std::vector<ResolvedLight> brakeLights;
        std::vector<ResolvedLight> reverseLights;
        std::vector<ResolvedLight> leftIndicators;
        std::vector<ResolvedLight> rightIndicators;
    };
}
