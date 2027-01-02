/**
 * @file VehicleLighting.hpp
 * @brief Manual and automatic vehicle lighting state controller and key bindings.
 */
#pragma once

#include "horizon/Animation/VehicleAnimation.hpp"
#include "horizon/Core/Math.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace horizon
{
    class World;

    /// @brief Public enumeration VehicleBeamMode declared in VehicleLighting.hpp.
    enum class VehicleBeamMode : std::int32_t
    {
        Off = 0,
        Low = 1,
        High = 2
    };

    // Data-driven, vehicle-independent lighting configuration (.hvlight).
    // Backward-compatible with VehicleAnimationConfig (.hvanim) via fromAnimationConfig().
    /// @brief Public struct VehicleLightingConfig declared in VehicleLighting.hpp.
    struct VehicleLightingConfig
    {
        std::int32_t formatVersion = 1;
        std::string profileName = "GenericVehicleLights";

        // Dynamic renderer emitters (persistent LightType::Spot objects; zero alloc per frame)
        bool enableDynamicLights = true;
        Vec3 headlightLeftOffset = Vec3(-0.66f, 0.72f, -2.18f);
        Vec3 headlightRightOffset = Vec3(0.66f, 0.72f, -2.18f);

        // Low-beam illumination (~4500K warm-white halogen/LED road beam)
        Vec3 lowBeamColor = Vec3(1.00f, 0.94f, 0.84f);
        float lowBeamIntensity = 8.5f;
        float lowBeamRange = 38.0f;
        float lowBeamInnerDeg = 20.0f;
        float lowBeamOuterDeg = 36.0f;
        float lowBeamPitchDeg = -8.0f;

        // High-beam illumination (~5600K cool-white long-throw beam)
        Vec3 highBeamColor = Vec3(0.95f, 0.97f, 1.00f);
        float highBeamIntensity = 16.5f;
        float highBeamRange = 76.0f;
        float highBeamInnerDeg = 26.0f;
        float highBeamOuterDeg = 46.0f;
        float highBeamPitchDeg = -2.5f;

        // Emissive lamp intensities (always active even when dynamic lights are disabled on low-end GPUs)
        float headlightLowEmissive = 2.0f;
        float headlightHighEmissive = 3.6f;
        float tailRunningEmissive = 0.45f;
        float brakeOnEmissive = 3.0f;
        float reverseOnEmissive = 2.2f;
        float indicatorOnEmissive = 2.4f;
        Vec3 brakeColor = Vec3(1.00f, 0.12f, 0.08f);
        Vec3 reverseColor = Vec3(0.95f, 0.96f, 1.00f);
        Vec3 indicatorColor = Vec3(1.00f, 0.56f, 0.08f);

        // Timing & smoothing
        float blinkFrequencyHz = 1.8f;
        float fadeRate = 16.0f;

        // Optional scene lamp mesh bindings (empty entries safely skipped)
        std::vector<std::string> headlightLeftNodes;
        std::vector<std::string> headlightRightNodes;
        std::vector<std::string> brakeLeftNodes;
        std::vector<std::string> brakeRightNodes;
        std::vector<std::string> reverseLeftNodes;
        std::vector<std::string> reverseRightNodes;
        std::vector<std::string> indicatorLeftNodes;
        std::vector<std::string> indicatorRightNodes;

        void sanitize() noexcept;
        [[nodiscard]] bool saveToFile(const std::string& path, std::string* outError = nullptr) const;
        [[nodiscard]] bool loadFromFile(const std::string& path, std::string* outError = nullptr);
        [[nodiscard]] static VehicleLightingConfig fromAnimationConfig(const VehicleAnimationConfig& animCfg);
    };

    // Configurable key bindings (GLFW key code integers; zero header leakage).
    /// @brief Public struct VehicleLightingKeyBindings declared in VehicleLighting.hpp.
    struct VehicleLightingKeyBindings
    {
        int keyHeadlights = 76;      // 'L'
        int keyHighBeam = 72;        // 'H'
        int keyLeftIndicator = 81;   // 'Q'
        int keyRightIndicator = 69;  // 'E'
        int keyHazards = 90;         // 'Z'
    };

    // Edge-triggered manual commands + live vehicle telemetry inputs.
    /// @brief Public struct VehicleLightingInputs declared in VehicleLighting.hpp.
    struct VehicleLightingInputs
    {
        bool toggleHeadlights = false;
        bool toggleHighBeam = false;
        bool toggleLeftIndicator = false;
        bool toggleRightIndicator = false;
        bool toggleHazards = false;

        float brakeInput = 0.0f;      // 0..1
        bool handbrakeActive = false;
        int currentGear = 1;          // -1 = Reverse (Jolt), 0 = Neutral, 1.. = Forward
        float speedMs = 0.0f;
    };

    /// @brief Public struct VehicleLightingState declared in VehicleLighting.hpp.
    struct VehicleLightingState
    {
        bool headlightsEnabled = false;
        bool highBeamSelected = false;
        VehicleBeamMode activeBeam = VehicleBeamMode::Off;
        bool leftIndicatorSelected = false;
        bool rightIndicatorSelected = false;
        bool hazardsEnabled = false;

        bool blinkPhaseOn = false;
        float oscillatorPhase = 0.0f; // 0..1 normalized cycle position
        bool leftIndicatorLit = false;
        bool rightIndicatorLit = false;
        bool brakeLightsLit = false;
        bool reverseLightsLit = false;

        // Live echoed inputs for runtime diagnostics (never hardcoded)
        float lastBrakeInput = 0.0f;
        bool lastHandbrakeActive = false;
        int lastGear = 1;

        float headlightEmissive = 0.0f;
        float brakeEmissive = 0.0f;
        float reverseEmissive = 0.0f;
        float leftIndicatorEmissive = 0.0f;
        float rightIndicatorEmissive = 0.0f;
        float emitterIntensity = 0.0f;
        float emitterRange = 0.0f;
        bool dynamicLightsActive = false;

        // Resolved lamp node binding diagnostics
        std::size_t boundHeadlightLeft = 0;
        std::size_t boundHeadlightRight = 0;
        std::size_t boundBrakeLeft = 0;
        std::size_t boundBrakeRight = 0;
        std::size_t boundReverseLeft = 0;
        std::size_t boundReverseRight = 0;
        std::size_t boundIndicatorLeft = 0;
        std::size_t boundIndicatorRight = 0;
        std::size_t missingBindingCount = 0;
    };

    // Zero-allocation-per-frame, reusable vehicle lighting controller.
    // Drives persistent LightType::Spot headlamp emitters + smooth emissive lens materials.
    /// @brief Public class VehicleLightingController declared in VehicleLighting.hpp.
    class VehicleLightingController
    {
    public:
        bool bind(World& world, std::uint64_t vehicleRootId, const VehicleLightingConfig& cfg);
        void unbind(World* world = nullptr) noexcept;
        void resetState() noexcept;

        void setDynamicLightsEnabled(bool enabled) noexcept { config.enableDynamicLights = enabled; }
        [[nodiscard]] bool areDynamicLightsEnabled() const noexcept { return config.enableDynamicLights; }

        void toggleHeadlights() noexcept;
        void toggleHighBeam() noexcept;
        void toggleLeftIndicator() noexcept;
        void toggleRightIndicator() noexcept;
        void toggleHazards() noexcept;

        void update(World& world, const VehicleLightingInputs& inputs, float deltaTime) noexcept;

        [[nodiscard]] bool isBound() const noexcept { return bound && rootId != 0; }
        [[nodiscard]] const VehicleLightingConfig& getConfig() const noexcept { return config; }
        [[nodiscard]] const VehicleLightingState& getState() const noexcept { return state; }
        [[nodiscard]] std::uint64_t getLeftEmitterId() const noexcept { return emitterIds[0]; }
        [[nodiscard]] std::uint64_t getRightEmitterId() const noexcept { return emitterIds[1]; }

    private:
        std::size_t resolveNodeList(
            const std::vector<std::uint64_t>& subtree,
            World& world,
            const std::vector<std::string>& names,
            std::vector<std::uint64_t>& outIds,
            std::size_t& missingCounter
        );
        static void applyEmissiveList(
            World& world,
            const std::vector<std::uint64_t>& ids,
            const Vec3& color,
            float intensity
        ) noexcept;

        std::uint64_t rootId = 0;
        std::array<std::uint64_t, 2> emitterIds{ 0, 0 };
        bool bound = false;
        float blinkTimer = 0.0f;

        VehicleLightingConfig config{};
        VehicleLightingState state{};

        std::vector<std::uint64_t> headlightLeftIds;
        std::vector<std::uint64_t> headlightRightIds;
        std::vector<std::uint64_t> brakeLeftIds;
        std::vector<std::uint64_t> brakeRightIds;
        std::vector<std::uint64_t> reverseLeftIds;
        std::vector<std::uint64_t> reverseRightIds;
        std::vector<std::uint64_t> indicatorLeftIds;
        std::vector<std::uint64_t> indicatorRightIds;
    };
}
