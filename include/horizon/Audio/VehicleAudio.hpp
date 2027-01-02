/**
 * @file VehicleAudio.hpp
 * @brief Telemetry-driven vehicle engine, road, skid, wind, and brake audio controller.
 */
#pragma once

#include "horizon/Audio/AudioBackend.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace horizon
{
    /// @brief Public struct VehicleEngineLayerConfig declared in VehicleAudio.hpp.
    struct VehicleEngineLayerConfig
    {
        std::string clipPath;          // Optional external WAV/MP3; empty = original procedural placeholder
        float rpmMin = 600.0f;
        float rpmPeak = 1200.0f;
        float rpmMax = 2400.0f;
        float basePitchRpm = 1200.0f;
        float minPitch = 0.60f;
        float maxPitch = 2.00f;
        float baseVolume = 0.35f;
    };

    // Data-driven, vehicle-independent audio configuration (.hvaudio).
    // Uses Horizon Engine's existing AudioEngine backend (44.1 kHz stereo, 3D spatial, zero new deps).
    /// @brief Public struct VehicleAudioConfig declared in VehicleAudio.hpp.
    struct VehicleAudioConfig
    {
        std::int32_t formatVersion = 1;
        std::string profileName = "GenericSportsCarAudio";

        // Category volumes (0..1)
        float masterVolume = 0.72f;
        float engineVolume = 0.85f;
        float exhaustVolume = 0.55f;
        float tyreVolume = 0.65f;
        float roadVolume = 0.55f;
        float windVolume = 0.34f;
        float effectsVolume = 0.60f;

        // Reference RPM & speed range
        float idleRpm = 900.0f;
        float redlineRpm = 7200.0f;
        float maxSpeedKmh = 240.0f;

        // Configurable RPM-crossfaded engine layers + optional exhaust layer
        VehicleEngineLayerConfig idleLayer    { "",  500.0f,  950.0f, 2200.0f,  950.0f, 0.80f, 1.35f, 0.36f };
        VehicleEngineLayerConfig lowLayer     { "", 1200.0f, 2400.0f, 4000.0f, 2400.0f, 0.65f, 1.55f, 0.42f };
        VehicleEngineLayerConfig midLayer     { "", 2600.0f, 4400.0f, 6000.0f, 4400.0f, 0.68f, 1.48f, 0.46f };
        VehicleEngineLayerConfig highLayer    { "", 4400.0f, 6400.0f, 8200.0f, 6200.0f, 0.72f, 1.45f, 0.50f };
        VehicleEngineLayerConfig exhaustLayer { "",  700.0f, 4200.0f, 8200.0f, 3800.0f, 0.50f, 1.85f, 0.34f };

        // Optional external paths for surface, wind, tyre & event sounds (empty = built-in procedural placeholder)
        std::string tyreRollPath;
        std::string tyreScreechPath;
        std::string windPath;
        std::string brakePath;
        std::string gearShiftPath;
        std::string indicatorTickPath;
        std::string indicatorTockPath;
        std::string handbrakePath;
        std::string engineStartPath;

        // Phase 11: Exhaust overrun pops & bangs (deterministic, occasional, RPM/load-aware)
        bool enableExhaustOverrun = true;
        float overrunMinRpm = 2200.0f;
        float overrunThrottleDropThreshold = 0.28f;
        float overrunVolume = 0.72f;
        std::string exhaustPopSoftPath;
        std::string exhaustPopMedPath;
        std::string exhaustBangPath;
        std::string exhaustPopFmodEvent; // Optional FMOD event (skipped cleanly if absent from bank)

        // Spatial 3D audio settings
        bool enableSpatial = true;
        Vec3 engineOffsetLocal = Vec3(0.0f, 0.65f, -1.25f);
        Vec3 exhaustOffsetLocal = Vec3(0.0f, 0.35f, 2.05f);
        float minDistance = 3.0f;
        float maxDistance = 70.0f;

        // Smoothing & low-end hardware controls
        float rpmSmoothRate = 14.0f;
        float gainSmoothRate = 10.0f;
        bool enableProceduralFallback = true;

        void sanitize() noexcept;
        [[nodiscard]] bool saveToFile(const std::string& path, std::string* outError = nullptr) const;
        [[nodiscard]] bool loadFromFile(const std::string& path, std::string* outError = nullptr);
        [[nodiscard]] static VehicleAudioConfig defaultSportsCarConfig();
        // Phase 11: Valiant GT 1982 5.7L Cross-Plane American V8 profile (prefers real valiant_*.wav + V8 synth fallback).
        [[nodiscard]] static VehicleAudioConfig valiantGT1982V8Config();
    };

    // Purely telemetry-driven input snapshot (no keyboard polling inside audio subsystem).
    /// @brief Public struct VehicleAudioInputs declared in VehicleAudio.hpp.
    struct VehicleAudioInputs
    {
        float engineRpm = 900.0f;
        float throttle = 0.0f;                 // 0..1
        float brake = 0.0f;                    // 0..1
        float engineLoad = -1.0f;              // <0 = derive smoothly from throttle & RPM delta
        int currentGear = 1;                   // -1 = Reverse, 0 = Neutral, 1.. = Forward
        float speedMs = 0.0f;
        int groundedWheelCount = 4;
        bool handbrakeActive = false;
        bool engineOn = true;                  // Ignition state (triggers Startup/Shutdown edges)
        float tireLoad = 0.5f;                 // Normalized effective vertical load (0..1)

        // Jolt Phase 1 tyre telemetry aggregates
        float maxWheelSlipRatio = 0.0f;
        float maxWheelSlipAngleDeg = 0.0f;
        float maxTractionSaturation = 0.0f;    // 0 = grip, 1 = limit, >1 = sliding
        SurfaceMaterialType surfaceType = SurfaceMaterialType::DryAsphalt;

        // Shared Phase 3 VehicleLightingController state (NO duplicate oscillator!)
        bool indicatorActive = false;          // left || right || hazard
        bool indicatorBlinkOn = false;

        // 3D world placement
        Vec3 vehiclePosition = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 vehicleForward = Vec3(0.0f, 0.0f, -1.0f);
        Vec3 vehicleVelocity = Vec3(0.0f, 0.0f, 0.0f);
        float cameraDistance = 7.0f;
    };

    // Backend-independent vehicle audio parameters & event triggers (shared by BuiltIn and FMOD).
    /// @brief Public struct VehicleAudioParameters declared in VehicleAudio.hpp.
    struct VehicleAudioParameters
    {
        float rpm = 900.0f;
        float engineLoad = 0.0f;               // 0..1
        float throttle = 0.0f;                 // 0..1
        int gear = 1;                          // -1=R, 0=N, 1..=Fwd
        float speedKmh = 0.0f;
        float slipAngleDeg = 0.0f;
        float slipAmount = 0.0f;               // combined-slip saturation (0 = grip, >=1 = sliding)
        int surfaceType = 0;                   // SurfaceMaterialType enum value
        float brakeAmount = 0.0f;              // 0..1
        float cameraDistance = 7.0f;           // meters
        float screechIntensity = 0.0f;         // 0..1 progressive, non-harsh slip mapping
        float rollIntensity = 0.0f;            // 0..1 speed/surface scaled
        float windIntensity = 0.0f;            // 0..1 high-speed aero
        bool gearShiftTriggered = false;
        bool handbrakeTriggered = false;
        bool indicatorTickTriggered = false;
        bool indicatorTockTriggered = false;
    };

    // Documented FMOD Studio event paths (see Audio/FMOD/Documentation/FMOD_PROJECT_SETUP.md).
    namespace VehicleFmodEvents
    {
        inline constexpr const char* kEngine    = "event:/Vehicle/Engine";
        inline constexpr const char* kExhaust   = "event:/Vehicle/Exhaust";
        inline constexpr const char* kTyreRoll  = "event:/Vehicle/Tyre/Rolling";
        inline constexpr const char* kTyreScreech = "event:/Vehicle/Tyre/Screech";
        inline constexpr const char* kWind      = "event:/Vehicle/Road/Wind";
        inline constexpr const char* kBrake     = "event:/Vehicle/Effects/Brake";
        inline constexpr const char* kGearShift = "event:/Vehicle/Effects/GearShift";
        inline constexpr const char* kHandbrake = "event:/Vehicle/Effects/Handbrake";
        inline constexpr const char* kIndicator = "event:/Vehicle/Effects/Indicator";
    }

    // Horizon Drive Phase 4.2.2 authored FMOD Studio events (HorizonVehicles.bank).
    namespace ValiantGTFmodEvents
    {
        inline constexpr const char* kEngine    = "event:/Vehicles/ValiantGT/Engine";
        inline constexpr const char* kGearshift = "event:/Vehicles/ValiantGT/Gearshift";
        inline constexpr const char* kTireSkid  = "event:/Vehicles/ValiantGT/TireSkid";
        inline constexpr const char* kRoad      = "event:/Vehicles/ValiantGT/Road";
        inline constexpr const char* kBrakes    = "event:/Vehicles/ValiantGT/Brakes";
        inline constexpr const char* kWind      = "event:/Vehicles/ValiantGT/Wind";
        inline constexpr const char* kStartup   = "event:/Vehicles/ValiantGT/Startup";
        inline constexpr const char* kShutdown  = "event:/Vehicles/ValiantGT/Shutdown";
        inline constexpr const char* kIndicator = "event:/Vehicles/ValiantGT/Indicator";
    }

    // Configurable event path set so any vehicle works with FMOD Studio banks.
    /// @brief Public struct VehicleAudioEventPaths declared in VehicleAudio.hpp.
    struct VehicleAudioEventPaths
    {
        const char* engine    = VehicleFmodEvents::kEngine;
        const char* exhaust   = VehicleFmodEvents::kExhaust;
        const char* road      = VehicleFmodEvents::kTyreRoll;
        const char* tireSkid  = VehicleFmodEvents::kTyreScreech;
        const char* wind      = VehicleFmodEvents::kWind;
        const char* brakes    = VehicleFmodEvents::kBrake;
        const char* gearshift = VehicleFmodEvents::kGearShift;
        const char* handbrake = VehicleFmodEvents::kHandbrake;
        const char* startup   = nullptr;
        const char* shutdown  = nullptr;
        const char* indicator = VehicleFmodEvents::kIndicator;
        bool useValiantSchema = false; // Uses RPM/Throttle/EngineLoad/Gear/EngineOn/WheelSlip/VehicleSpeed/SurfaceType/TireLoad/BrakeInput/Handbrake

        static VehicleAudioEventPaths valiantGT() noexcept
        {
            VehicleAudioEventPaths p;
            p.engine    = ValiantGTFmodEvents::kEngine;
            p.exhaust   = nullptr; // Exhaust load is integrated directly inside ValiantGT/Engine
            p.road      = ValiantGTFmodEvents::kRoad;
            p.tireSkid  = ValiantGTFmodEvents::kTireSkid;
            p.wind      = ValiantGTFmodEvents::kWind;
            p.brakes    = ValiantGTFmodEvents::kBrakes;
            p.gearshift = ValiantGTFmodEvents::kGearshift;
            p.handbrake = nullptr; // Handbrake trigger is integrated inside ValiantGT/Brakes
            p.startup   = ValiantGTFmodEvents::kStartup;
            p.shutdown  = ValiantGTFmodEvents::kShutdown;
            p.indicator = ValiantGTFmodEvents::kIndicator;
            p.useValiantSchema = true;
            return p;
        }
    };

    /// @brief Public struct VehicleAudioState declared in VehicleAudio.hpp.
    struct VehicleAudioState
    {
        bool bound = false;
        bool muted = false;
        bool paused = false;
        bool usingProceduralPlaceholders = false;
        bool usingRealWavAssets = false;
        std::size_t loadedResourceCount = 0;
        std::size_t missingResourceCount = 0;
        std::size_t activeVoiceCount = 0;

        float smoothedRpm = 900.0f;
        float smoothedLoad = 0.0f;
        float smoothedThrottle = 0.0f;
        float smoothedSpeedMs = 0.0f;
        float smoothedSaturation = 0.0f;

        bool isAccelerating = false;
        int lastGear = 1;
        std::uint32_t gearShiftEventCount = 0;
        std::uint32_t indicatorClickCount = 0;
        std::uint32_t handbrakeEventCount = 0;
        std::uint32_t exhaustPopEventCount = 0;
        std::uint32_t exhaustBangEventCount = 0;
        std::uint32_t unexpectedStopRestartCount = 0;
        bool exhaustPopTriggeredThisFrame = false;
        float lastExhaustPopIntensity = 0.0f; // 0..1 synced with VehicleVFX exhaust puff/ember

        const char* activeLayerName = "Idle";
        std::array<float, 4> layerWeights{ 1.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, 5> layerVolumes{}; // Idle, Low, Mid, High, Exhaust
        float enginePitch = 1.0f;
        float engineVolume = 0.0f;
        float exhaustVolume = 0.0f;
        float tyreRollVolume = 0.0f;
        float tyreScreechVolume = 0.0f;
        float roadVolume = 0.0f;
        float windVolume = 0.0f;
        float brakeVolume = 0.0f;
        float surfaceRollScale = 1.0f;
        float surfaceScreechScale = 1.0f;
        SurfaceMaterialType activeSurface = SurfaceMaterialType::DryAsphalt;
    };

    // Reusable, telemetry-driven, zero-allocation-per-frame vehicle audio controller.
    // Built directly on Horizon Engine's existing AudioEngine.
    /// @brief Public class VehicleAudioController declared in VehicleAudio.hpp.
    class VehicleAudioController
    {
    public:
        bool bind(AudioEngine& audio, const VehicleAudioConfig& cfg, std::string* outWarning = nullptr);
        void unbind(AudioEngine& audio) noexcept;
        void update(AudioEngine& audio, const VehicleAudioInputs& inputs, float deltaTime) noexcept;

        // Backend-independent API (Phase 4.2/4.2.2): drives FMOD or any IAudioBackend with identical parameters.
        bool bindBackend(IAudioBackend& backend, const VehicleAudioConfig& cfg, std::string* outWarning = nullptr);
        bool bindBackend(IAudioBackend& backend, const VehicleAudioConfig& cfg, const VehicleAudioEventPaths& paths, std::string* outWarning = nullptr);
        void unbindBackend(IAudioBackend& backend) noexcept;
        void updateBackend(IAudioBackend& backend, const VehicleAudioInputs& inputs, float deltaTime) noexcept;
        [[nodiscard]] const VehicleAudioParameters& getLastParameters() const noexcept { return lastParams; }

        void setMuted(bool muted) noexcept { state.muted = muted; }
        [[nodiscard]] bool isMuted() const noexcept { return state.muted; }
        void setPaused(bool paused) noexcept { state.paused = paused; }
        [[nodiscard]] bool isPaused() const noexcept { return state.paused; }
        void setMasterVolume(float volume) noexcept;
        void resetOverrunState() noexcept;

        [[nodiscard]] bool isBound() const noexcept { return state.bound; }
        [[nodiscard]] const VehicleAudioConfig& getConfig() const noexcept { return config; }
        [[nodiscard]] const VehicleAudioState& getState() const noexcept { return state; }
        [[nodiscard]] VoiceHandle getEngineVoiceHandle(std::size_t layerIndex) const noexcept
        {
            return (layerIndex <= static_cast<std::size_t>(kExhaust)) ? loopVoices[layerIndex] : kInvalidVoiceHandle;
        }
        // Backend loop slots: 0=Engine, 1=Exhaust, 2=Road, 3=TireSkid, 4=Wind, 5=Brakes
        [[nodiscard]] AudioEventHandle getBackendEventHandle(std::size_t slot) const noexcept
        {
            return (slot < backendLoopEvents.size()) ? backendLoopEvents[slot] : kInvalidAudioEventHandle;
        }

        // Deterministic helper for tests: evaluates triangular RPM crossfade weight [0..1].
        static float evaluateLayerWeight(const VehicleEngineLayerConfig& layer, float rpm) noexcept;

    private:
        enum LoopSlot : int
        {
            kIdle = 0,
            kLow,
            kMid,
            kHigh,
            kExhaust,
            kTyreRoll,
            kTyreScreech,
            kWind,
            kBrake,
            kLoopCount
        };

        std::string registerOrLoadClip(
            AudioEngine& audio,
            const std::string& clipId,
            const std::string& externalPath,
            int proceduralKind,
            std::size_t& outLoaded,
            std::size_t& outMissing
        );

        void updateExhaustOverrun(
            float rawRpm,
            float rawThr,
            bool gearUpshift,
            float dt,
            bool& outPop,
            bool& outBang,
            float& outIntensity
        ) noexcept;

        static void ensureProceduralClip(AudioEngine& audio, const std::string& clipId, int kind);
        VoiceHandle startPersistentLoop(AudioEngine& audio, const std::string& clipId, const Vec3& pos);

        VehicleAudioConfig config{};
        VehicleAudioState state{};
        std::string clipPrefix;

        std::array<VoiceHandle, kLoopCount> loopVoices{};
        std::array<AudioEventHandle, 6> backendLoopEvents{}; // Engine, Exhaust, Road, TireSkid, Wind, Brakes
        VehicleAudioEventPaths backendPaths{};
        bool backendBound = false;
        bool exhaustPopEventAvailable = false;
        bool prevEngineOn = true;
        bool prevEngineOnInit = false;
        SurfaceMaterialType stableSurface = SurfaceMaterialType::DryAsphalt;
        SurfaceMaterialType candidateSurface = SurfaceMaterialType::DryAsphalt;
        float candidateSurfaceTimer = 0.0f;
        bool surfaceInitialized = false;
        VehicleAudioParameters lastParams{};
        std::string gearShiftClip;
        std::string indicatorTickClip;
        std::string indicatorTockClip;
        std::string handbrakeClip;
        std::string engineStartClip;
        std::string exhaustPopSoftClip;
        std::string exhaustPopMedClip;
        std::string exhaustBangClip;

        // Deterministic exhaust overrun state
        float prevRawThrottle = 0.0f;
        float overrunTimer = 0.0f;
        float overrunNextPopTimer = 0.0f;
        float overrunCooldown = 0.0f;
        int overrunPopsRemaining = 0;
        std::uint32_t overrunRng = 0x19820808u;

        float prevRpm = 900.0f;
        int prevGear = 1;
        bool prevGearInit = false;
        bool prevIndicatorBlink = false;
        bool prevHandbrake = false;
        bool playedStart = false;
    };
}
