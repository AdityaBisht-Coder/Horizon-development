/**
 * @file VehicleSuspension.hpp
 * @brief Spring-damper suspension force calculation and surface query interface.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleWheel.hpp"

#include <cstdint>

namespace horizon
{
    /// @brief Public struct SurfaceHit declared in VehicleSuspension.hpp.
    struct SurfaceHit
    {
        bool hit = false;
        float distance = 0.0f;
        Vec3 point = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 normal = Vec3(0.0f, 1.0f, 0.0f);
        std::uint64_t entityId = 0;
        float frictionMultiplier = 1.0f;
    };

    // Lightweight abstraction letting VehicleSuspension query PhysicsWorld meshes,
    // procedural heightfields, flat test planes, or custom tracks with zero heap allocation.
    /// @brief Public class IVehicleSurfaceQuery declared in VehicleSuspension.hpp.
    class IVehicleSurfaceQuery
    {
    public:
        virtual ~IVehicleSurfaceQuery() = default;
        virtual bool raycast(
            const Vec3& origin,
            const Vec3& direction,
            float maxDistance,
            std::uint64_t ignoreEntityId,
            SurfaceHit& outHit
        ) const = 0;
    };

    /// @brief Public class VehicleSuspension declared in VehicleSuspension.hpp.
    class VehicleSuspension
    {
    public:
        // Evaluates one wheel's suspension raycast, spring-damper force, and bump-stop clamping.
        static void updateWheel(
            const WheelMountConfig& cfg,
            VehicleWheelState& state,
            const Vec3& attachWorld,
            const Vec3& downDirWorld,
            float dt,
            std::uint64_t ignoreEntityId,
            const IVehicleSurfaceQuery& surface
        ) noexcept;

        // Transfers vertical anti-roll stiffness across a left/right wheel pair.
        static void applyAntiRollPair(
            const WheelMountConfig& cfgL,
            const WheelMountConfig& cfgR,
            VehicleWheelState& stateL,
            VehicleWheelState& stateR
        ) noexcept;
    };
}
