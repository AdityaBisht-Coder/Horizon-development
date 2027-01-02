/**
 * @file VehicleConfig.hpp
 * @brief Vehicle drivetrain, torque curve, wheel mount, steering, and tire configuration structs.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration DrivetrainLayout declared in VehicleConfig.hpp.
    enum class DrivetrainLayout : std::int32_t
    {
        FWD = 0,
        RWD = 1,
        AWD = 2
    };

    /// @brief Public struct TorqueCurvePoint declared in VehicleConfig.hpp.
    struct TorqueCurvePoint
    {
        float rpm = 1000.0f;
        float torqueNm = 180.0f;
    };

    /// @brief Public struct WheelMountConfig declared in VehicleConfig.hpp.
    struct WheelMountConfig
    {
        Vec3 attachmentLocal = Vec3(0.0f, 0.0f, 0.0f); // Relative to chassis origin (above hub at rest)
        bool isFront = true;
        bool isLeft = true;
        bool driven = true;
        bool handbrakeAffected = false;
        float brakeBias = 0.25f;                // Fraction of total brake torque on this wheel

        float radius = 0.34f;                   // Meters
        float width = 0.23f;                    // Meters (for visual/debug)
        float wheelInertia = 1.15f;             // kg·m^2 (rotational inertia around axle)

        float suspensionRestLength = 0.32f;     // Rest spring length from attachment to wheel hub (m)
        float suspensionMaxCompression = 0.16f; // Max upward bump travel from rest (m)
        float suspensionMaxExtension = 0.14f;   // Max downward droop travel from rest (m)
        float springStiffness = 32000.0f;       // N/m
        float compressionDamping = 3200.0f;     // N·s/m (bump)
        float reboundDamping = 4200.0f;         // N·s/m (droop)
        float antiRollStiffness = 9500.0f;      // N/m across left/right axle pair
    };

    /// @brief Public struct SteeringConfig declared in VehicleConfig.hpp.
    struct SteeringConfig
    {
        float maxSteerAngleDeg = 32.0f;
        float steerRateDegPerSec = 95.0f;
        float returnRateDegPerSec = 130.0f;
        float speedSensitivity = 0.018f;        // Reduces max steer at high speed: 1 / (1 + v*k)
        bool enableAckermann = true;
        float wheelbase = 2.64f;                // Distance between front and rear axles (m)
        float trackWidth = 1.74f;               // Lateral distance between left and right wheels (m)
    };

    /// @brief Public struct TireConfig declared in VehicleConfig.hpp.
    struct TireConfig
    {
        // Simplified Pacejka Magic Formula: y = D * sin(C * atan(B*x - E*(B*x - atan(B*x))))
        float peakGripLong = 1.12f;             // Base longitudinal friction coefficient mu_x
        float peakGripLat = 1.18f;              // Base lateral friction coefficient mu_y
        float pacejkaBLong = 10.0f;
        float pacejkaCLong = 1.65f;
        float pacejkaELong = 0.65f;
        float pacejkaBLat = 8.5f;
        float pacejkaCLat = 1.45f;
        float pacejkaELat = 0.55f;
        float nominalLoad = 3600.0f;            // Reference tire load (N)
        float loadSensitivity = 0.08f;          // Grip drop per (load / nominalLoad - 1)
        float rollingResistance = 0.014f;       // Rolling drag coefficient
        float handbrakeGripFactor = 0.36f;      // Rear lateral grip multiplier while handbrake pulled
        float lowSpeedRegularization = 1.2f;    // m/s stabilizer for slip denominator near standstill
    };

    /// @brief Public struct DrivetrainConfig declared in VehicleConfig.hpp.
    struct DrivetrainConfig
    {
        DrivetrainLayout layout = DrivetrainLayout::AWD;
        float awdFrontSplit = 0.42f;            // 0 = pure rear, 1 = pure front
        float idleRpm = 900.0f;
        float redlineRpm = 7200.0f;
        float engineBrakingTorque = 65.0f;      // Nm at zero throttle (scaled by RPM fraction)
        float finalDrive = 3.73f;
        float drivetrainEfficiency = 0.88f;
        bool automaticTransmission = true;
        float autoShiftUpRpm = 6400.0f;
        float autoShiftDownRpm = 2400.0f;
        float shiftDelaySec = 0.16f;
        // Gear ratio indexing: [0]=Reverse (negative), [1]=Neutral (0), [2..N]=Forward gears
        std::vector<float> gearRatios = { -3.20f, 0.0f, 3.60f, 2.24f, 1.54f, 1.16f, 0.92f, 0.74f };
        std::vector<TorqueCurvePoint> torqueCurve = {
            { 900.0f,  175.0f },
            { 2000.0f, 285.0f },
            { 3500.0f, 365.0f },
            { 5000.0f, 415.0f },
            { 6200.0f, 395.0f },
            { 7200.0f, 320.0f }
        };
    };

    /// @brief Public struct BrakeConfig declared in VehicleConfig.hpp.
    struct BrakeConfig
    {
        float maxBrakeTorque = 6400.0f;         // Total service brake torque across all 4 wheels (Nm, ~1.05g peak)
        float handbrakeTorque = 4200.0f;        // Total rear handbrake torque (Nm)
        float frontBrakeBias = 0.64f;           // 64% front / 36% rear distribution
        bool enableAbs = true;
        float absSlipThreshold = 0.20f;         // Engage ABS bleed when braking slip exceeds threshold
        float absReleaseThreshold = 0.11f;      // Re-apply brake pressure once slip recovers below threshold
        float absMinPressure = 0.18f;           // Minimum regulated pressure fraction (never fully drops brakes)
        float absMinSpeedMs = 1.6f;             // Disable ABS below ~5.8 km/h for clean standstill hold
        float absPressureReleaseRate = 10.0f;   // Fast pressure bleed rate (1/s)
        float absPressureApplyRate = 6.0f;      // Controlled pressure re-apply rate (1/s)
        float brakeRiseRate = 9.0f;             // Pedal apply rate (1/s, crisp response)
        float brakeFallRate = 12.0f;            // Pedal release rate (1/s)
    };

    /// @brief Public struct VehicleConfig declared in VehicleConfig.hpp.
    struct VehicleConfig
    {
        std::string name = "HorizonGT_RoadCar";
        float mass = 1420.0f;                   // kg
        Vec3 centerOfMassLocal = Vec3(0.0f, 0.42f, -0.05f);
        Vec3 chassisHalfExtents = Vec3(0.92f, 0.56f, 2.18f);
        Vec3 chassisColliderOffset = Vec3(0.0f, 0.80f, 0.0f);
        float aerodynamicDragCoeff = 0.31f;
        float frontalArea = 2.08f;              // m^2
        float airDensity = 1.225f;              // kg/m^3
        float downforceCoeff = 0.48f;           // Cl*A equivalent pushing car down at speed
        float linearDamping = 0.02f;
        float angularDamping = 0.12f;
        float gravity = 9.81f;                  // m/s^2 (positive magnitude; applied downward)
        float collisionRestitution = 0.22f;
        float collisionFriction = 0.45f;

        std::array<WheelMountConfig, 4> wheels{}; // [0]=FL, [1]=FR, [2]=RL, [3]=RR
        SteeringConfig steering{};
        TireConfig tire{};
        DrivetrainConfig drivetrain{};
        BrakeConfig brakes{};

        void sanitize() noexcept;
        [[nodiscard]] bool saveToFile(const std::string& path, std::string* outError = nullptr) const;
        [[nodiscard]] bool loadFromFile(const std::string& path, std::string* outError = nullptr);

        // Factory preset matching Horizon Drive's sculpted GT coupe & Audi TT wheel mounts.
        [[nodiscard]] static VehicleConfig defaultRoadCarConfig();
        // Phase 11: Heavy classic 1982 American RWD V8 muscle car (Valiant GT V0.6).
        [[nodiscard]] static VehicleConfig valiantGT1982MuscleCarConfig();
    };
}
