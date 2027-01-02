/**
 * @file JoltPhysicsBackend.hpp
 * @brief Jolt Physics v5.7.0 backend adapter, vehicle configuration, and tyre grip settings.
 */
#pragma once

#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    class World;
    class GameObject;
    class Mesh;

    namespace jolt
    {
        // Collision layer mapping for experimental Jolt Physics world.
        inline constexpr std::uint16_t kLayerNonMoving = 0;
        inline constexpr std::uint16_t kLayerMoving = 1;

        // Wheel collision test strategy supported by Jolt v5.7.0.
        enum class WheelTesterType : std::int32_t
        {
            Ray = 0,
            CastSphere = 1,
            CastCylinder = 2
        };

        struct JoltBackendConfig
        {
            std::size_t tempAllocatorBytes = 10u * 1024u * 1024u; // 10 MB fixed scratch arena (zero per-frame heap alloc)
            std::uint32_t maxBodies = 4096;
            std::uint32_t numBodyMutexes = 0; // auto
            std::uint32_t maxBodyPairs = 8192;
            std::uint32_t maxContactConstraints = 4096;
            int maxWorkerThreads = 2; // Conservative for low-end / integrated-GPU laptops (0 = single-threaded)
        };

        // Configurable per-vehicle tyre grip & traction parameters (balanced simulation).
        // Applied natively through Jolt's WheeledVehicleController friction curves & impulse callback.
        struct TyreGripConfig
        {
            float baseFriction = 1.05f;              // Global base tyre friction scalar
            float frontGripMultiplier = 1.00f;       // Front axle balance (<1 mild understeer, >1 sharper turn-in)
            float rearGripMultiplier = 1.08f;        // Rear axle balance (planted sports-car stability)
            float longitudinalGrip = 1.08f;          // Acceleration/braking grip multiplier
            float lateralGrip = 1.12f;               // Cornering grip multiplier
            float loadSensitivity = 0.14f;           // Grip drop under high vertical load transfer (0..0.40)
            float nominalWheelLoadN = 3500.0f;       // Reference static wheel load (N)
            float combinedSlipStrength = 1.0f;       // 0 = independent box (legacy), 1 = true friction ellipse
            float slideGripRetention = 0.80f;        // Sliding grip floor multiplier under extreme slip
            float tractionRecoveryRate = 9.0f;       // Smooth recovery rate (1/s) after sliding (prevents snap-back)
            float surfaceFrictionMultiplier = 1.0f;  // Runtime global weather/surface multiplier
        };

        // Phase 2: Configurable per-axle suspension, anti-roll, and steering dynamics.
        // Applied natively through Jolt's WheelSettingsWV, SpringSettings & VehicleAntiRollBar.
        struct SuspensionDynamicsConfig
        {
            float frontFrequencyHz = 1.62f;           // Front natural spring frequency (Hz)
            float rearFrequencyHz = 1.72f;            // Rear slightly stiffer for planted sports-car balance
            float frontCompressionDamping = 0.72f;    // Front bump damping ratio
            float rearCompressionDamping = 0.75f;     // Rear bump damping ratio
            float frontReboundDamping = 0.90f;        // Front rebound damping ratio (stops bounce cleanly!)
            float rearReboundDamping = 0.92f;         // Rear rebound damping ratio
            float maxCompressionTravel = 0.16f;       // Upward bump travel from nominal rest length (m)
            float maxExtensionTravel = 0.12f;         // Downward droop travel from nominal rest length (m)
            float preloadLength = 0.0f;               // Jolt mSuspensionPreloadLength (m)
            float frontAntiRollScale = 1.65f;         // Front ARB multiplier (sharpens turn-in, limits inner lift)
            float rearAntiRollScale = 1.30f;          // Rear ARB multiplier (balanced sports oversteer/traction)
            float steerSpeedSensitivity = 0.022f;     // 1 / (1 + v * k): calm high-speed, crisp low-speed
        };

        struct JoltVehicleExtraConfig
        {
            WheelTesterType testerType = WheelTesterType::CastCylinder;
            float suspensionFrequencyHz = 1.65f;     // Legacy fallback if suspension override disabled
            float suspensionDampingRatio = 0.78f;    // Legacy fallback damping ratio
            float antiRollScale = 1.45f;             // Legacy unified ARB multiplier
            float maxPitchRollAngleDeg = 60.0f;
            float limitedSlipRatio = 1.45f;
            float clutchStrength = 13.5f;
            float wheelAngularDamping = 0.18f;
            float brakeMaxTorqueScale = 1.0f;
            float maxSlopeAngleDeg = 75.0f;
            bool enableAntiRollBars = true;
            bool enableSpeedSensitiveSteer = true;
            bool enableAckermannApprox = true;
            bool enableAbs = true;
            float absSlipThreshold = 0.20f;
            float absReleaseThreshold = 0.11f;
            float absMinPressure = 0.18f;
            float absMinSpeedMs = 1.6f;
            float absPressureReleaseRate = 10.0f;
            float absPressureApplyRate = 6.0f;
            // Progressive keyboard-friendly input shaping (1/s rates; 0 = instant binary input)
            float throttleRiseRate = 4.2f;
            float throttleFallRate = 7.5f;
            float brakeRiseRate = 9.0f;
            float brakeFallRate = 12.0f;
            float steerTurnRate = 4.6f;
            float steerReturnRate = 7.5f;
            // Overrides drivetrain layout for quick RWD vs AWD A/B evaluation (defaultRoadCarConfig is AWD; prompt starts RWD sports car).
            bool useRwdSportsCar = true;
            SurfaceMaterialType defaultSurface = SurfaceMaterialType::DryAsphalt;
            TyreGripConfig tyre{};
            SuspensionDynamicsConfig suspension{};
            bool usePhase2Suspension = true;
            std::string debugName = "JoltVehicle";

            [[nodiscard]] static JoltVehicleExtraConfig valiantGT1982MuscleCar();
        };

        struct JoltWheelTelemetry
        {
            bool grounded = false;
            float suspensionLength = 0.32f;
            float compression = 0.0f;           // Travel compressed from max extension (m)
            float extension = 0.0f;             // Travel extended past rest length (m >= 0)
            float compressionVelocity = 0.0f;   // m/s (+ compressing, - rebounding)
            float maxCompressionTravel = 0.16f; // Configured bump limit (m)
            float maxExtensionTravel = 0.12f;   // Configured droop limit (m)
            float suspensionImpulse = 0.0f;
            float longitudinalImpulse = 0.0f;
            float lateralImpulse = 0.0f;
            float longitudinalSlip = 0.0f;
            float lateralSlipRad = 0.0f;
            float lateralSlipDeg = 0.0f;
            float tractionSaturation = 0.0f;
            float effectiveGrip = 1.0f;
            float combinedLongFriction = 0.0f;
            float combinedLatFriction = 0.0f;
            float brakeImpulse = 0.0f;
            float brakeTorqueNm = 0.0f;
            float absPressure = 1.0f;
            float angularVelocity = 0.0f;
            float spinAngleRad = 0.0f;
            float steerAngleRad = 0.0f;
            bool absActive = false;
            SurfaceMaterialType surfaceType = SurfaceMaterialType::DryAsphalt;
            float surfaceFriction = 1.05f;
            Vec3 contactPoint = Vec3(0.0f, 0.0f, 0.0f);
            Vec3 contactNormal = Vec3(0.0f, 1.0f, 0.0f);
            Vec3 worldHubPosition = Vec3(0.0f, 0.0f, 0.0f);
        };

        struct JoltVehicleTelemetry
        {
            Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
            Quat orientation{};
            Vec3 linearVelocity = Vec3(0.0f, 0.0f, 0.0f);
            Vec3 angularVelocity = Vec3(0.0f, 0.0f, 0.0f);
            Vec3 linearAcceleration = Vec3(0.0f, 0.0f, 0.0f);
            float speedMs = 0.0f;
            float forwardSpeedMs = 0.0f;
            float verticalVelocityMs = 0.0f;   // Directly measured chassis Vy (m/s)
            float chassisRollDeg = 0.0f;       // Gravity-referenced body roll (deg, + right down)
            float chassisPitchDeg = 0.0f;      // Gravity-referenced body pitch (deg, + nose up, - nose dive)
            float frontLoadShare = 0.5f;       // Measured front axle share of total normal impulse (0..1)
            float rearLoadShare = 0.5f;        // Measured rear axle share of total normal impulse (0..1)
            float speedKmh = 0.0f;
            float engineRpm = 900.0f;
            float engineTorqueNm = 0.0f;
            int currentGear = 1; // -1=R, 0=N, 1..=Fwd
            float throttle = 0.0f;
            float brake = 0.0f;
            float steerInput = 0.0f;
            float steerAngleDeg = 0.0f;
            float handbrake = 0.0f;
            float fixedTimeStep = 1.0f / 120.0f;
            double simulationTime = 0.0;
            double lastStepCpuMs = 0.0;
            int groundedWheelCount = 0;
            bool collisionOccurred = false;
            std::array<JoltWheelTelemetry, 4> wheels{};

            // Convert cleanly into Horizon's common VehicleTelemetry snapshot for UI/C# reuse.
            [[nodiscard]] VehicleTelemetry toHorizonTelemetry() const noexcept;
        };

        struct JoltWorldStats
        {
            std::uint32_t totalBodies = 0;
            std::uint32_t activeBodies = 0;
            std::uint32_t activeVehicles = 0;
            double lastStepCpuMs = 0.0;
            double totalSimTime = 0.0;
            std::uint64_t totalSubSteps = 0;
            std::size_t tempAllocatorUsedBytes = 0;
        };

        struct JoltRaycastResult
        {
            bool hit = false;
            std::uint32_t bodyIdRaw = 0xFFFFFFFFu;
            float distance = 0.0f;
            Vec3 point = Vec3(0.0f, 0.0f, 0.0f);
            Vec3 normal = Vec3(0.0f, 1.0f, 0.0f);
            float friction = 1.0f;
        };

        // Isolated Jolt Physics handle (no <Jolt/...> leaks into engine headers!).
        class JoltPhysicsBackend
        {
        public:
            JoltPhysicsBackend();
            ~JoltPhysicsBackend();

            JoltPhysicsBackend(const JoltPhysicsBackend&) = delete;
            JoltPhysicsBackend& operator=(const JoltPhysicsBackend&) = delete;

            bool initialize(const JoltBackendConfig& cfg = {}, std::string* outError = nullptr);
            void shutdown() noexcept;
            [[nodiscard]] bool isInitialized() const noexcept { return initialized; }

            static const char* getPinnedVersion() noexcept { return "5.7.0"; }
            static const char* getPinnedCommit() noexcept { return "cf16769bb0ede9c45d57d06068ff0689e9702f5c"; }

            struct Impl;
            Impl* getImpl() noexcept { return impl.get(); }
            const Impl* getImpl() const noexcept { return impl.get(); }

        private:
            std::unique_ptr<Impl> impl;
            bool initialized = false;
        };

        class JoltRigidBodyHandle
        {
        public:
            std::uint32_t rawId = 0xFFFFFFFFu;
            std::uint64_t horizonEntityId = 0;
            [[nodiscard]] bool isValid() const noexcept { return rawId != 0xFFFFFFFFu; }
        };

        class JoltVehicle;

        class JoltPhysicsWorld
        {
        public:
            explicit JoltPhysicsWorld(JoltPhysicsBackend& backendRef);
            ~JoltPhysicsWorld();

            JoltPhysicsWorld(const JoltPhysicsWorld&) = delete;
            JoltPhysicsWorld& operator=(const JoltPhysicsWorld&) = delete;

            bool initialize(std::string* outError = nullptr);
            void shutdown() noexcept;
            [[nodiscard]] bool isInitialized() const noexcept { return initialized; }

            void setGravity(const Vec3& g) noexcept;
            [[nodiscard]] Vec3 getGravity() const noexcept;
            void setFixedTimeStep(float dt) noexcept;
            [[nodiscard]] float getFixedTimeStep() const noexcept { return fixedDt; }
            void setMaxSubSteps(int maxSteps) noexcept;
            void optimizeBroadPhase();

            // Static & dynamic collision geometry creation
            JoltRigidBodyHandle addStaticBox(const Vec3& center, const Vec3& halfExtents, const Quat& rot = {},
                                             SurfaceMaterialType surface = SurfaceMaterialType::DryAsphalt,
                                             std::uint64_t entityId = 0);
            JoltRigidBodyHandle addDynamicBox(const Vec3& center, const Vec3& halfExtents, float mass,
                                              const Quat& rot = {}, float friction = 0.6f, float restitution = 0.15f,
                                              std::uint64_t entityId = 0);
            JoltRigidBodyHandle addDynamicSphere(const Vec3& center, float radius, float mass,
                                                 float friction = 0.6f, float restitution = 0.25f,
                                                 std::uint64_t entityId = 0);
            JoltRigidBodyHandle addStaticMesh(const std::vector<Vec3>& triangleVerts,
                                              SurfaceMaterialType surface = SurfaceMaterialType::DryAsphalt,
                                              std::uint64_t entityId = 0);
            bool removeBody(JoltRigidBodyHandle& handle);

            // Body queries & manipulation
            [[nodiscard]] Vec3 getBodyPosition(const JoltRigidBodyHandle& handle) const;
            [[nodiscard]] Quat getBodyOrientation(const JoltRigidBodyHandle& handle) const;
            [[nodiscard]] Vec3 getBodyLinearVelocity(const JoltRigidBodyHandle& handle) const;
            [[nodiscard]] Vec3 getBodyAngularVelocity(const JoltRigidBodyHandle& handle) const;
            void setBodyPositionAndRotation(const JoltRigidBodyHandle& handle, const Vec3& pos, const Quat& rot);
            void setBodyLinearVelocity(const JoltRigidBodyHandle& handle, const Vec3& vel);
            void setBodySurfaceMaterial(std::uint32_t bodyIdRaw, SurfaceMaterialType surface);
            [[nodiscard]] SurfaceMaterialType getBodySurfaceMaterial(std::uint32_t bodyIdRaw) const noexcept;

            // Queries
            bool raycast(const Vec3& origin, const Vec3& direction, float maxDist,
                         JoltRaycastResult& outResult, std::uint32_t ignoreBodyRaw = 0xFFFFFFFFu) const;

            // Fixed-step accumulator update (120 Hz default)
            int update(float frameDt);
            void stepFixed(float dt);

            // Vehicles owned by this Jolt world
            JoltVehicle* createVehicle(const VehicleConfig& cfg, const JoltVehicleExtraConfig& extra = {},
                                       std::uint64_t entityId = 0, std::string* outError = nullptr);
            bool destroyVehicle(JoltVehicle* vehicle);
            [[nodiscard]] const std::vector<std::unique_ptr<JoltVehicle>>& getVehicles() const noexcept { return vehicles; }

            // Collect debug wireframe lines via JPH::DebugRendererSimple (bodies, shapes, constraints, contacts)
            void collectDebugLines(std::vector<VehicleDebugLine>& outLines, bool drawShapes = true, bool drawConstraints = true) const;

            [[nodiscard]] JoltWorldStats getStats() const noexcept;

            struct Impl;
            Impl* getImpl() noexcept { return impl.get(); }
            const Impl* getImpl() const noexcept { return impl.get(); }

        private:
            JoltPhysicsBackend& backend;
            std::unique_ptr<Impl> impl;
            std::vector<std::unique_ptr<JoltVehicle>> vehicles;
            float fixedDt = 1.0f / 120.0f;
            float accumulator = 0.0f;
            int maxSubSteps = 8;
            bool initialized = false;
        };

        class JoltVehicle
        {
        public:
            JoltVehicle(JoltPhysicsWorld& worldRef, const VehicleConfig& cfg,
                        const JoltVehicleExtraConfig& extra, std::uint64_t ownerEntityId);
            ~JoltVehicle();

            JoltVehicle(const JoltVehicle&) = delete;
            JoltVehicle& operator=(const JoltVehicle&) = delete;

            bool initialize(std::string* outError = nullptr);
            void shutdown() noexcept;
            [[nodiscard]] bool isValid() const noexcept { return initialized; }

            void reset(const Vec3& worldPos, const Quat& worldRot);
            void setInputs(const VehicleInputs& inputs);
            void setAutomaticTransmission(bool autoMode);
            void setGear(int displayGear); // -1=R, 0=N, 1..=Fwd
            void setWheelTesterType(WheelTesterType testerType);
            void setSurfaceFrictionOverride(float friction);
            void setTyreGripConfig(const TyreGripConfig& tyreCfg) noexcept;
            [[nodiscard]] const TyreGripConfig& getTyreGripConfig() const noexcept { return extraConfig.tyre; }
            void setSuspensionDynamicsConfig(const SuspensionDynamicsConfig& suspCfg) noexcept;
            [[nodiscard]] const SuspensionDynamicsConfig& getSuspensionDynamicsConfig() const noexcept { return extraConfig.suspension; }

            void preStep(float dt);
            void postStep(float dt);

            [[nodiscard]] JoltVehicleTelemetry getTelemetry() const;
            [[nodiscard]] const VehicleConfig& getConfig() const noexcept { return baseConfig; }
            [[nodiscard]] const JoltVehicleExtraConfig& getExtraConfig() const noexcept { return extraConfig; }
            [[nodiscard]] std::uint64_t getOwnerEntityId() const noexcept { return ownerId; }
            [[nodiscard]] JoltRigidBodyHandle getBodyHandle() const noexcept { return bodyHandle; }
            [[nodiscard]] Vec3 getInterpolatedPosition(float alpha) const noexcept;
            [[nodiscard]] Quat getInterpolatedOrientation(float alpha) const noexcept;
            void collectDebugLines(std::vector<VehicleDebugLine>& outLines) const;

            struct Impl;

        private:
            JoltPhysicsWorld& world;
            VehicleConfig baseConfig;
            JoltVehicleExtraConfig extraConfig;
            std::uint64_t ownerId = 0;
            JoltRigidBodyHandle bodyHandle{};
            std::unique_ptr<Impl> impl;
            bool initialized = false;

            VehicleInputs currentInputs{};
            Vec3 prevPosition = Vec3(0.0f, 0.0f, 0.0f);
            Quat prevOrientation{};
            Vec3 prevVelocity = Vec3(0.0f, 0.0f, 0.0f);
            Vec3 lastAccel = Vec3(0.0f, 0.0f, 0.0f);
            float smoothedSteerInput = 0.0f;
            float smoothedThrottleInput = 0.0f;
            float smoothedBrakeInput = 0.0f;
            double simTime = 0.0;
        };

        // Clean Horizon <-> Jolt scene adapter (never leaks Jolt headers into World/Renderer/Editor).
        class JoltPhysicsAdapter
        {
        public:
            // Extracts world-space triangles from a Horizon GameObject/Mesh and registers a static Jolt MeshShape.
            static JoltRigidBodyHandle addStaticMeshFromObject(
                JoltPhysicsWorld& joltWorld,
                const World& horizonWorld,
                const GameObject& object,
                SurfaceMaterialType surface = SurfaceMaterialType::DryAsphalt
            );

            // Extracts guardrail wall boxes along a polyline for solid collision response in Jolt.
            static std::vector<JoltRigidBodyHandle> addGuardrailWalls(
                JoltPhysicsWorld& joltWorld,
                const std::vector<VehicleWallSegment>& segments,
                SurfaceMaterialType surface = SurfaceMaterialType::DryAsphalt
            );

            // Synchronizes a JoltVehicle's chassis + 4 wheels directly onto Horizon's car hierarchy.
            static void syncVehicleToHierarchy(
                World& horizonWorld,
                GameObject& carRoot,
                const JoltVehicle& vehicle
            );
        };
    }
}
