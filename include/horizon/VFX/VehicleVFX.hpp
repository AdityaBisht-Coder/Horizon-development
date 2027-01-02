/**
 * @file VehicleVFX.hpp
 * @brief Physics-driven tire smoke, dust, skid-mark, brake, and exhaust VFX state.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Renderer/EnvironmentSystems.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration VfxParticleKind declared in VehicleVFX.hpp.
    enum class VfxParticleKind : std::uint8_t
    {
        TyreSmoke = 0,
        WaterSpray = 1,
        GravelChip = 2,
        GravelDust = 3,
        GrassDebris = 4,
        DirtDust = 5,
        ExhaustGas = 6,
        BrakeDust = 7
    };

    /// @brief Public struct VfxParticle declared in VehicleVFX.hpp.
    struct VfxParticle
    {
        Vec3 position{};
        Vec3 velocity{};
        Vec3 color{ 0.8f, 0.8f, 0.8f };
        float size = 0.25f;
        float endSize = 1.0f;
        float baseAlpha = 0.45f;
        float age = 0.0f;
        float lifetime = 1.0f;
        float rotation = 0.0f;
        float rotSpeed = 0.0f;
        float gravity = 0.0f;
        float drag = 1.2f;
        VfxParticleKind kind = VfxParticleKind::TyreSmoke;
        bool active = false;
    };

    // Flat GPU-ready particle instance (40 bytes/instance, tightly packed).
    /// @brief Public struct ParticleGpuInstance declared in VehicleVFX.hpp.
    struct ParticleGpuInstance
    {
        float posX = 0.0f;
        float posY = 0.0f;
        float posZ = 0.0f;
        float size = 0.25f;
        float r = 1.0f;
        float g = 1.0f;
        float b = 1.0f;
        float a = 0.0f;
        float rotation = 0.0f;
        float kind = 0.0f;
    };

    // Flat GPU-ready skid mark vertex (32 bytes/vertex, 6 vertices per segment).
    /// @brief Public struct SkidGpuVertex declared in VehicleVFX.hpp.
    struct SkidGpuVertex
    {
        float posX = 0.0f;
        float posY = 0.0f;
        float posZ = 0.0f;
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        float a = 0.0f;
        float edgeU = 0.0f; // -1..+1 across tyre width for feathered tread profile
    };

    /// @brief Public struct VehicleVfxConfig declared in VehicleVFX.hpp.
    struct VehicleVfxConfig
    {
        std::size_t maxParticles = 1024;
        std::size_t maxSkidSegments = 2048; // Total ring capacity across all 4 wheels

        float maxEmitDistance = 120.0f;
        float maxRenderDistance = 160.0f;
        float skidLifetimeSec = 28.0f;
        float skidMinSegmentLength = 0.20f;
        float skidMaxSegmentLength = 3.50f;
        float skidSurfaceOffset = 0.024f; // Lift slightly along contact normal to avoid Z-fighting

        // Slip / brake trigger thresholds (strictly telemetry-driven; zero activation on normal grip).
        float smokeSatThreshold = 0.78f;
        float smokeSlipRatioThreshold = 0.34f;
        float smokeSlipAngleDegThreshold = 10.5f;
        float skidSatThreshold = 0.80f;
        float skidSlipRatioThreshold = 0.36f;
        float skidSlipAngleDegThreshold = 11.0f;
        float minWheelLinearSpeedMs = 1.8f;

        // Configurable emission caps (particles/sec per wheel at full slip).
        float maxSmokeRatePerWheel = 34.0f;
        float maxDustRatePerWheel = 28.0f;
        float maxChipRatePerWheel = 18.0f;
        float maxSprayRatePerWheel = 26.0f;
        float maxBrakeDustRatePerWheel = 12.0f;
        float maxExhaustRatePerOutlet = 14.0f;

        // Visual-only brake heat proxy (explicitly NOT physical brake temperature telemetry).
        bool enableBrakeHeatProxy = true;
        float brakeHeatChargeRate = 0.24f; // per second at full brake + high speed
        float brakeHeatCoolRate = 0.14f;
        float brakeGlowThreshold = 0.42f;

        // Local-space exhaust outlet positions & direction (Horizon local forward = -Z, rear = +Z).
        // Default populated by VehicleVfxConfig::horizonGTCoupe() from actual horizon_gt_coupe.glb vertices.
        std::vector<Vec3> exhaustOutletsLocal;
        Vec3 exhaustDirLocal{ 0.0f, 0.08f, 1.0f };
        bool engineRunning = true;

        std::uint32_t rngSeed = 0x56465831u;

        void sanitize() noexcept;

        // Verified against horizon_gt_coupe.glb node 4 (GT_WarmSilverTrim) rear vertices (z > 2.0):
        // Quad tips at y=0.240, z=2.190; left X = -0.540, -0.400; right X = +0.400, +0.540.
        [[nodiscard]] static VehicleVfxConfig horizonGTCoupe();
        [[nodiscard]] static VehicleVfxConfig defaultVehicle();
    };

    /// @brief Public struct VehicleVfxDiagnostics declared in VehicleVFX.hpp.
    struct VehicleVfxDiagnostics
    {
        std::size_t activeParticles = 0;
        std::size_t particleCapacity = 0;
        std::size_t visibleParticles = 0;
        std::size_t culledParticles = 0;
        std::size_t activeSkidSegments = 0;
        std::size_t skidCapacity = 0;
        std::size_t visibleSkidSegments = 0;
        std::uint8_t smokeEmittingMask = 0;    // bit 0..3 = FL, FR, RL, RR
        std::uint8_t skidGeneratingMask = 0;   // bit 0..3 = FL, FR, RL, RR
        bool exhaustEmitting = false;
        float totalSmokeRate = 0.0f;
        float totalExhaustRate = 0.0f;
        std::array<float, 4> wheelSlipSat{};
        std::array<float, 4> wheelSlipRatio{};
        std::array<float, 4> wheelSlipAngleDeg{};
        std::array<float, 4> wheelSmokeIntensity{};
        std::array<float, 4> wheelSkidIntensity{};
        std::array<float, 4> brakeHeatProxy{};     // Visual approximation only [0..1]
        std::array<float, 4> brakeGlowIntensity{}; // [0..1]
        std::array<SurfaceMaterialType, 4> wheelSurface{
            SurfaceMaterialType::DryAsphalt,
            SurfaceMaterialType::DryAsphalt,
            SurfaceMaterialType::DryAsphalt,
            SurfaceMaterialType::DryAsphalt
        };
        double updateCpuUs = 0.0;
        double buildGpuCpuUs = 0.0;
        std::size_t drawCalls = 0;
        std::size_t particleDrawCalls = 0;
        std::size_t skidDrawCalls = 0;
    };

    // Headless, zero-allocation (post-configure), deterministic physics-driven VFX simulation.
    /// @brief Public class VehicleVFXSystem declared in VehicleVFX.hpp.
    class VehicleVFXSystem
    {
    public:
        VehicleVFXSystem() = default;
        explicit VehicleVFXSystem(const VehicleVfxConfig& cfg);

        void configure(const VehicleVfxConfig& cfg);
        void reset() noexcept;

        [[nodiscard]] const VehicleVfxConfig& getConfig() const noexcept { return config; }
        void setEngineRunning(bool running) noexcept { config.engineRunning = running; }
        void setBrakeBiasFront(float frontBias) noexcept;

        // Advances all particles, exhaust, brake heat proxy, and skid marks from live vehicle telemetry.
        void update(
            const VehicleTelemetry& telemetry,
            const VehicleConfig& vehicleCfg,
            const Vec3& cameraPos,
            float deltaTime
        ) noexcept;

        // Phase 11: Emits a brief, restrained exhaust pop puff / subtle warm ember flash synced to audio overrun.
        void triggerExhaustPop(const VehicleTelemetry& telemetry, float intensity) noexcept;

        // Builds culled & sorted GPU buffers into pre-allocated internal vectors (zero per-frame heap alloc).
        void buildGpuBuffers(
            const Vec3& cameraPos,
            const Frustum* frustum = nullptr
        ) noexcept;

        [[nodiscard]] const std::vector<ParticleGpuInstance>& getParticleInstances() const noexcept { return gpuParticles; }
        [[nodiscard]] const std::vector<SkidGpuVertex>& getSkidVertices() const noexcept { return gpuSkidVerts; }
        [[nodiscard]] const VehicleVfxDiagnostics& getDiagnostics() const noexcept { return diag; }
        [[nodiscard]] VehicleVfxDiagnostics& getDiagnosticsMutable() noexcept { return diag; }

        // Test/inspection accessors
        [[nodiscard]] std::size_t getActiveParticleCount() const noexcept { return diag.activeParticles; }
        [[nodiscard]] std::size_t getActiveSkidSegmentCount() const noexcept { return diag.activeSkidSegments; }
        [[nodiscard]] std::size_t countParticlesByKind(VfxParticleKind kind) const noexcept;

    private:
        struct SkidSegment
        {
            Vec3 p0L{}, p0R{}, p1L{}, p1R{};
            Vec3 color{};
            float baseAlpha = 0.0f;
            float age = 0.0f;
            float lifetime = 28.0f;
            SurfaceMaterialType surface = SurfaceMaterialType::DryAsphalt;
            bool active = false;
        };

        struct WheelStripState
        {
            bool hasPrev = false;
            Vec3 prevCenter{};
            Vec3 prevLeft{};
            Vec3 prevRight{};
            Vec3 prevNormal{ 0.0f, 1.0f, 0.0f };
            float prevAlpha = 0.0f;
            SurfaceMaterialType prevSurface = SurfaceMaterialType::DryAsphalt;
        };

        struct ParticleSortEntry
        {
            std::uint32_t poolIndex = 0;
            float distSq = 0.0f;
        };

        float rand01() noexcept;
        float randRange(float lo, float hi) noexcept;
        void emitParticle(const VfxParticle& p) noexcept;
        void emitSkidSegment(
            std::size_t wheelIdx,
            const Vec3& contactPos,
            const Vec3& contactNormal,
            const Vec3& wheelRight,
            float halfWidth,
            float alpha,
            SurfaceMaterialType surface,
            const Vec3& color
        ) noexcept;
        void breakWheelStrip(std::size_t wheelIdx) noexcept;

        VehicleVfxConfig config{};
        float frontBrakeBias = 0.64f;
        std::uint32_t rngState = 0x56465831u;

        std::vector<VfxParticle> particles;
        std::size_t particleCursor = 0;

        std::vector<SkidSegment> skidSegments;
        std::size_t skidCursor = 0;
        std::array<WheelStripState, 4> wheelStrips{};

        // Fractional emission accumulators for framerate-independent emission rates.
        std::array<float, 4> smokeAccum{};
        std::array<float, 4> dustAccum{};
        std::array<float, 4> chipAccum{};
        std::array<float, 4> sprayAccum{};
        std::array<float, 4> brakeDustAccum{};
        std::vector<float> exhaustAccum;

        // Pre-allocated GPU upload & back-to-front sort buffers (zero per-frame heap alloc).
        std::vector<ParticleSortEntry> sortScratch;
        std::vector<ParticleGpuInstance> gpuParticles;
        std::vector<SkidGpuVertex> gpuSkidVerts;

        VehicleVfxDiagnostics diag{};
    };
}
