/**
 * @file VehicleDrivetrain.hpp
 * @brief Engine torque curve, clutch, differential, and automatic/manual gearbox model.
 */
#pragma once

#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleWheel.hpp"

#include <array>

namespace horizon
{
    // Engine torque curve, clutch coupling, manual/automatic transmission, differential split,
    // service brake distribution, handbrake locking, and ABS-ready modulation.
    /// @brief Public class VehicleDrivetrain declared in VehicleDrivetrain.hpp.
    class VehicleDrivetrain
    {
    public:
        void reset(const DrivetrainConfig& cfg) noexcept;

        void setAutomaticTransmission(bool enabled) noexcept { automaticMode = enabled; }
        [[nodiscard]] bool isAutomaticTransmission() const noexcept { return automaticMode; }

        // Gear index: 0 = Reverse, 1 = Neutral, 2..N = Forward gears.
        void setGearIndex(const DrivetrainConfig& cfg, int gearIdx) noexcept;
        [[nodiscard]] int getGearIndex() const noexcept { return currentGearIndex; }
        [[nodiscard]] int getDisplayGear() const noexcept; // -1 = R, 0 = N, 1.. = Fwd
        [[nodiscard]] float getEngineRpm() const noexcept { return engineRpm; }
        [[nodiscard]] bool isShifting() const noexcept { return shiftTimer > 0.0f; }

        [[nodiscard]] static float evaluateTorqueCurve(const DrivetrainConfig& cfg, float rpm) noexcept;

        void update(
            const DrivetrainConfig& driveCfg,
            const BrakeConfig& brakeCfg,
            const std::array<WheelMountConfig, 4>& wheelCfgs,
            std::array<VehicleWheelState, 4>& wheels,
            float throttleInput,
            float brakeInput,
            bool handbrakeActive,
            float forwardSpeed,
            float dt
        ) noexcept;

    private:
        int currentGearIndex = 2; // 1st gear
        float engineRpm = 900.0f;
        float shiftTimer = 0.0f;
        bool automaticMode = true;
    };
}
