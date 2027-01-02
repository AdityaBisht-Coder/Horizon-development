/**
 * @file VehicleTire.hpp
 * @brief Simplified Pacejka Magic Formula tire force model.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleWheel.hpp"

namespace horizon
{
    /// @brief Public struct TireForceResult declared in VehicleTire.hpp.
    struct TireForceResult
    {
        Vec3 worldForce = Vec3(0.0f, 0.0f, 0.0f);
        float longForce = 0.0f;
        float latForce = 0.0f;
        float slipRatio = 0.0f;
        float slipAngleRad = 0.0f;
    };

    // Simplified Pacejka Magic Formula tire model with load sensitivity & friction ellipse constraint.
    /// @brief Public class VehicleTire declared in VehicleTire.hpp.
    class VehicleTire
    {
    public:
        static float magicFormula(float slip, float B, float C, float D, float E) noexcept;

        static TireForceResult computeForces(
            const TireConfig& tireCfg,
            const WheelMountConfig& wheelCfg,
            const VehicleWheelState& wheelState,
            const Vec3& wheelForwardWorld,
            const Vec3& wheelRightWorld,
            const Vec3& contactPointVelocity,
            bool handbrakeActive,
            float surfaceFrictionMultiplier = 1.0f
        ) noexcept;
    };
}
