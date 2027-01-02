/**
 * @file VehiclePhysics.hpp
 * @brief Built-in 120 Hz vehicle simulation controller, inputs, debug lines, and telemetry.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleBody.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleDrivetrain.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleSuspension.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleTire.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleWheel.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace horizon
{
    /// @brief Public struct VehicleInputs declared in VehiclePhysics.hpp.
    struct VehicleInputs
    {
        float throttle = 0.0f;  // 0..1
        float brake = 0.0f;     // 0..1
        float steer = 0.0f;     // -1 (left) .. +1 (right)
        bool handbrake = false;
    };

    /// @brief Public struct VehicleDebugLine declared in VehiclePhysics.hpp.
    struct VehicleDebugLine
    {
        Vec3 start;
        Vec3 end;
        Vec3 color;
    };

    /// @brief Public struct VehicleWallSegment declared in VehiclePhysics.hpp.
    struct VehicleWallSegment
    {
        Vec3 a;
        Vec3 b;
        float height = 1.4f;
        float restitution = 0.25f;
        float friction = 0.45f;
    };

    /// @brief Public struct VehicleStaticBox declared in VehiclePhysics.hpp.
    struct VehicleStaticBox
    {
        AABB box;
        float restitution = 0.20f;
        float friction = 0.45f;
        std::uint64_t entityId = 0;
    };

    // Flat POD telemetry snapshot safe for Editor UI & C# ABI marshaling.
    /// @brief Public struct VehicleTelemetry declared in VehiclePhysics.hpp.
    struct VehicleTelemetry
    {
        Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
        Quat orientation{};
        Vec3 linearVelocity = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 angularVelocity = Vec3(0.0f, 0.0f, 0.0f);
        float speedMs = 0.0f;
        float forwardSpeedMs = 0.0f;
        float verticalVelocityMs = 0.0f;    // Measured chassis Vy (m/s)
        float chassisRollDeg = 0.0f;        // Measured gravity-ref roll (deg)
        float chassisPitchDeg = 0.0f;       // Measured gravity-ref pitch (deg, + nose up)
        float frontLoadShare = 0.5f;        // Measured front axle load share (0..1)
        float rearLoadShare = 0.5f;         // Measured rear axle load share (0..1)
        float speedKmh = 0.0f;
        float engineRpm = 900.0f;
        float engineTorqueNm = 0.0f;
        int currentGear = 1;       // -1=R, 0=N, 1..=Fwd
        float throttle = 0.0f;
        float brake = 0.0f;
        float steerAngleDeg = 0.0f;
        float fixedTimeStep = 1.0f / 120.0f;
        double simulationTime = 0.0;
        double lastStepCpuMs = 0.0;
        int groundedWheelCount = 0;
        bool handbrake = false;
        bool collisionOccurred = false;
        std::array<VehicleWheelState, 4> wheels{};
    };

    class World;
    class PhysicsWorld;

    // Complete 120 Hz fixed-timestep vehicle dynamics simulation (zero heap allocations inside stepFixed).
    /// @brief Public class VehiclePhysics declared in VehiclePhysics.hpp.
    class VehiclePhysics
    {
    public:
        static constexpr float kDefaultFixedDt = 1.0f / 120.0f;
        static constexpr int kDefaultMaxSubSteps = 8;

        VehiclePhysics();
        explicit VehiclePhysics(const VehicleConfig& cfg, std::uint64_t ownerEntityId = 0);

        void configure(const VehicleConfig& cfg, std::uint64_t ownerEntityId = 0) noexcept;
        const VehicleConfig& getConfig() const noexcept { return config; }
        std::uint64_t getOwnerEntityId() const noexcept { return ownerId; }

        void reset(const Vec3& worldPos, const Quat& worldRot) noexcept;
        void setInputs(const VehicleInputs& newInputs) noexcept;
        const VehicleInputs& getInputs() const noexcept { return inputs; }

        void setAutomaticTransmission(bool autoMode) noexcept { drivetrain.setAutomaticTransmission(autoMode); }
        bool isAutomaticTransmission() const noexcept { return drivetrain.isAutomaticTransmission(); }
        void setGearIndex(int gearIdx) noexcept { drivetrain.setGearIndex(config.drivetrain, gearIdx); }

        void setFixedTimeStep(float dt) noexcept;
        float getFixedTimeStep() const noexcept { return fixedDt; }
        void setMaxSubSteps(int maxSteps) noexcept;
        void setActive(bool active) noexcept { isActive = active; }
        bool getActive() const noexcept { return isActive; }

        // Optional guardrail polyline walls & static AABBs (used for lightweight high-speed roadside collision).
        void setGuardrailSegments(std::vector<VehicleWallSegment> segments);
        void clearGuardrailSegments() noexcept;
        void setStaticBoxes(std::vector<VehicleStaticBox> boxes);
        void clearStaticBoxes() noexcept;

        // Accumulates variable frame dt and executes deterministic 120 Hz physics sub-steps.
        // Returns the number of fixed sub-steps executed.
        int update(float frameDt, const IVehicleSurfaceQuery& surface);

        // Executes exactly one fixed physics step of duration dt (ideal for unit tests & lock-step runners).
        void stepFixed(float dt, const IVehicleSurfaceQuery& surface);

        // Interpolation alpha in [0, 1] after the latest update().
        [[nodiscard]] float getInterpolationAlpha() const noexcept;
        [[nodiscard]] Vec3 getInterpolatedPosition() const noexcept;
        [[nodiscard]] Quat getInterpolatedOrientation() const noexcept;

        [[nodiscard]] const VehicleBody& getBody() const noexcept { return body; }
        [[nodiscard]] VehicleBody& getBody() noexcept { return body; }
        [[nodiscard]] const std::array<VehicleWheelState, 4>& getWheels() const noexcept { return wheels; }
        [[nodiscard]] VehicleTelemetry getTelemetry() const noexcept;

        // Populates wireframe debug lines: suspension rays, contact ticks, tire forces, chassis box, COM cross.
        void collectDebugLines(std::vector<VehicleDebugLine>& outLines) const;

        // Lightweight collision between two vehicles (chassis sphere/box impulse).
        static bool resolveVehiclePairCollision(VehiclePhysics& a, VehiclePhysics& b) noexcept;

    private:
        void updateSteering(float dt) noexcept;
        void resolveStaticEnvironmentCollisions() noexcept;
        void applyBarrierImpulse(const Vec3& contactPt, const Vec3& wallNormal, float penetration,
                                 float restitution, float friction) noexcept;

        VehicleConfig config;
        std::uint64_t ownerId = 0;
        VehicleBody body;
        VehicleDrivetrain drivetrain;
        std::array<VehicleWheelState, 4> wheels{};
        VehicleInputs inputs{};

        std::vector<VehicleWallSegment> guardrails;
        std::vector<VehicleStaticBox> staticBoxes;

        float fixedDt = kDefaultFixedDt;
        float accumulator = 0.0f;
        int maxSubSteps = kDefaultMaxSubSteps;
        float centerSteerRad = 0.0f;
        double simTime = 0.0;
        double lastStepCpuMs = 0.0;
        bool isActive = true;
        bool hadCollisionLastStep = false;
    };

    // Default surface query adapter backed by Horizon's PhysicsWorld (uses triangle-mesh raycast + collider raycast).
    class PhysicsWorldSurfaceQuery final : public IVehicleSurfaceQuery
    {
    public:
        PhysicsWorldSurfaceQuery(const World& worldRef, const PhysicsWorld& physRef, bool preferMeshes = true) noexcept
            : world(worldRef), physics(physRef), useMeshes(preferMeshes)
        {
        }

        bool raycast(
            const Vec3& origin,
            const Vec3& direction,
            float maxDistance,
            std::uint64_t ignoreEntityId,
            SurfaceHit& outHit
        ) const override;

    private:
        const World& world;
        const PhysicsWorld& physics;
        bool useMeshes = true;
    };
}
