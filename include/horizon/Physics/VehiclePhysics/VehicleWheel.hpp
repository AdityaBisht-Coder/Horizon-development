/**
 * @file VehicleWheel.hpp
 * @brief Per-wheel runtime state snapshot for the built-in vehicle physics backend.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"

#include <cstdint>

namespace horizon
{
    /// @brief Public struct VehicleWheelState declared in VehicleWheel.hpp.
    struct VehicleWheelState
    {
        bool grounded = false;
        std::uint64_t contactEntityId = 0;
        Vec3 contactPoint = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 contactNormal = Vec3(0.0f, 1.0f, 0.0f);
        Vec3 worldAttachPoint = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 worldHubPosition = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 lastForceDir = Vec3(0.0f, 0.0f, 0.0f);

        // Suspension
        float suspensionLength = 0.32f;     // Current attach -> hub length (m)
        float compression = 0.0f;           // Travel compressed from max extension (m)
        float extension = 0.0f;             // Travel extended past rest length (m >= 0)
        float maxCompressionTravel = 0.16f; // Configured bump limit from rest (m)
        float maxExtensionTravel = 0.12f;   // Configured droop limit from rest (m)
        float prevCompression = 0.0f;
        float compressionVelocity = 0.0f;   // m/s (+ = compressing)
        float suspensionForce = 0.0f;       // N (spring + damper + anti-roll)
        float antiRollForce = 0.0f;         // N
        float normalLoad = 0.0f;            // Effective tire vertical load (N >= 0)

        // Steering & rotation
        float steerAngleRad = 0.0f;         // + = left yaw (Horizon +Y CCW)
        float angularVelocity = 0.0f;       // rad/s (+ = rolling forward)
        float spinAngleRad = 0.0f;          // Integrated visual rotation angle (rad)

        // Tire kinematics & forces
        float slipRatio = 0.0f;
        float slipAngleRad = 0.0f;
        float slipAngleDeg = 0.0f;
        float tractionSaturation = 0.0f;    // 0 = full grip, 1 = limit, >1 = sliding (audio/VFX ready)
        float effectiveGrip = 1.0f;         // Load- & surface-adjusted effective friction coefficient
        SurfaceMaterialType surfaceType = SurfaceMaterialType::DryAsphalt;
        float surfaceFriction = 1.05f;
        float longForce = 0.0f;             // N (along wheel forward tangent)
        float latForce = 0.0f;              // N (along wheel right tangent)
        float driveTorque = 0.0f;           // Nm
        float brakeTorque = 0.0f;           // Nm
        float absPressure = 1.0f;           // Regulated ABS brake pressure fraction [0..1]
        bool isLocked = false;
        bool absActive = false;

        void reset(const WheelMountConfig& cfg) noexcept;
    };
}
