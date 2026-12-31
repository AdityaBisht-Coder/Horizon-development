#include "horizon/Physics/VehiclePhysics/VehicleDrivetrain.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    void VehicleDrivetrain::reset(const DrivetrainConfig& cfg) noexcept
    {
        currentGearIndex = 2; // 1st forward gear
        engineRpm = cfg.idleRpm;
        shiftTimer = 0.0f;
        automaticMode = cfg.automaticTransmission;
    }

    void VehicleDrivetrain::setGearIndex(const DrivetrainConfig& cfg, int gearIdx) noexcept
    {
        const int maxIdx = static_cast<int>(cfg.gearRatios.size()) - 1;
        currentGearIndex = std::clamp(gearIdx, 0, std::max(0, maxIdx));
    }

    int VehicleDrivetrain::getDisplayGear() const noexcept
    {
        if (currentGearIndex == 0) return -1;
        if (currentGearIndex == 1) return 0;
        return currentGearIndex - 1;
    }

    float VehicleDrivetrain::evaluateTorqueCurve(const DrivetrainConfig& cfg, float rpm) noexcept
    {
        const auto& c = cfg.torqueCurve;
        if (c.empty()) return 250.0f;
        if (rpm <= c.front().rpm) return c.front().torqueNm;
        if (rpm >= c.back().rpm) return c.back().torqueNm;
        for (std::size_t i = 0; i + 1 < c.size(); ++i)
        {
            if (rpm >= c[i].rpm && rpm <= c[i + 1].rpm)
            {
                const float span = std::max(1.0f, c[i + 1].rpm - c[i].rpm);
                const float t = (rpm - c[i].rpm) / span;
                return c[i].torqueNm + (c[i + 1].torqueNm - c[i].torqueNm) * t;
            }
        }
        return c.back().torqueNm;
    }

    void VehicleDrivetrain::update(
        const DrivetrainConfig& driveCfg,
        const BrakeConfig& brakeCfg,
        const std::array<WheelMountConfig, 4>& wheelCfgs,
        std::array<VehicleWheelState, 4>& wheels,
        float throttleInput,
        float brakeInput,
        bool handbrakeActive,
        float forwardSpeed,
        float dt
    ) noexcept
    {
        const float throttle = std::clamp(throttleInput, 0.0f, 1.0f);
        const float brake = std::clamp(brakeInput, 0.0f, 1.0f);
        const int maxGearIdx = static_cast<int>(driveCfg.gearRatios.size()) - 1;

        // Average driven wheel RPM.
        float drivenOmegaSum = 0.0f;
        int drivenCount = 0;
        for (int i = 0; i < 4; ++i)
        {
            const bool isDriven =
                (driveCfg.layout == DrivetrainLayout::AWD) ||
                (driveCfg.layout == DrivetrainLayout::FWD && wheelCfgs[i].isFront) ||
                (driveCfg.layout == DrivetrainLayout::RWD && !wheelCfgs[i].isFront);
            if (isDriven)
            {
                drivenOmegaSum += wheels[i].angularVelocity;
                ++drivenCount;
            }
        }
        const float avgDrivenOmega = (drivenCount > 0) ? (drivenOmegaSum / static_cast<float>(drivenCount)) : 0.0f;
        const float ratio = (currentGearIndex >= 0 && currentGearIndex <= maxGearIdx) ? driveCfg.gearRatios[currentGearIndex] : 0.0f;
        const float totalRatio = ratio * driveCfg.finalDrive;

        // Engine RPM coupled to driven wheels (with smooth idle floor for clutch slip at launch).
        constexpr float kRadToRpm = 60.0f / (2.0f * kPi);
        const float wheelCoupledRpm = std::fabs(avgDrivenOmega * totalRatio) * kRadToRpm;
        const float launchFloor = driveCfg.idleRpm + throttle * 1600.0f;
        const float targetRpm = std::clamp(std::max(wheelCoupledRpm, launchFloor), driveCfg.idleRpm, driveCfg.redlineRpm);
        engineRpm += (targetRpm - engineRpm) * std::clamp(dt * 12.0f, 0.0f, 1.0f);

        // Automatic transmission shifting with cooldown & hysteresis.
        if (shiftTimer > 0.0f) shiftTimer = std::max(0.0f, shiftTimer - dt);
        if (automaticMode && shiftTimer <= 0.0f)
        {
            if (currentGearIndex == 0 && forwardSpeed > -0.25f && throttle > 0.1f && brake < 0.1f)
            {
                currentGearIndex = 2; // Shift R -> 1st
                shiftTimer = driveCfg.shiftDelaySec;
            }
            else if (currentGearIndex >= 2 && forwardSpeed < 0.05f && brake > 0.2f && throttle < 0.1f)
            {
                // Require vehicle fully stopped (< 0.05 m/s) before engaging Reverse on continued brake hold.
                currentGearIndex = 0;
                shiftTimer = driveCfg.shiftDelaySec;
            }
            else if (currentGearIndex >= 2 && currentGearIndex < maxGearIdx && engineRpm >= driveCfg.autoShiftUpRpm)
            {
                ++currentGearIndex;
                shiftTimer = driveCfg.shiftDelaySec;
            }
            else if (currentGearIndex > 2 && engineRpm <= driveCfg.autoShiftDownRpm)
            {
                --currentGearIndex;
                shiftTimer = driveCfg.shiftDelaySec;
            }
        }

        // Compute engine torque (cut cleanly during active gear shifts or at redline).
        float engineTorque = 0.0f;
        if (shiftTimer <= 0.0f && currentGearIndex != 1)
        {
            const float activeRatio = driveCfg.gearRatios[std::clamp(currentGearIndex, 0, maxGearIdx)];
            const float maxTorque = evaluateTorqueCurve(driveCfg, engineRpm);
            const float revCut = (engineRpm >= driveCfg.redlineRpm * 0.995f) ? 0.0f : 1.0f;
            const float effThrottle = (currentGearIndex == 0) ? std::max(throttle, brake) : throttle;
            if (effThrottle > 0.02f)
            {
                engineTorque = maxTorque * effThrottle * revCut;
            }
            else
            {
                const float rpmNorm = std::clamp((engineRpm - driveCfg.idleRpm) / std::max(1.0f, driveCfg.redlineRpm - driveCfg.idleRpm), 0.0f, 1.0f);
                engineTorque = -driveCfg.engineBrakingTorque * rpmNorm;
            }

            const float totalWheelTorque = engineTorque * activeRatio * driveCfg.finalDrive * driveCfg.drivetrainEfficiency;
            float frontShare = 0.0f;
            float rearShare = 0.0f;
            if (driveCfg.layout == DrivetrainLayout::FWD) frontShare = 1.0f;
            else if (driveCfg.layout == DrivetrainLayout::RWD) rearShare = 1.0f;
            else { frontShare = driveCfg.awdFrontSplit; rearShare = 1.0f - driveCfg.awdFrontSplit; }

            for (int i = 0; i < 4; ++i)
            {
                const float axleShare = wheelCfgs[i].isFront ? (frontShare * 0.5f) : (rearShare * 0.5f);
                wheels[i].driveTorque = totalWheelTorque * axleShare;
            }
        }
        else
        {
            for (int i = 0; i < 4; ++i) wheels[i].driveTorque = 0.0f;
        }

        // Service brake distribution + handbrake + ABS-ready modulation.
        const float effServiceBrake = (currentGearIndex == 0 && forwardSpeed < -0.1f) ? throttle : brake;
        for (int i = 0; i < 4; ++i)
        {
            const float bias = wheelCfgs[i].isFront ? (brakeCfg.frontBrakeBias * 0.5f) : ((1.0f - brakeCfg.frontBrakeBias) * 0.5f);
            float tBrake = effServiceBrake * brakeCfg.maxBrakeTorque * bias;
            if (handbrakeActive && wheelCfgs[i].handbrakeAffected)
            {
                tBrake += brakeCfg.handbrakeTorque * 0.5f;
            }

            wheels[i].absActive = false;
            // Allow ABS to hold ~75% of brake torque near peak slip instead of dumping pressure too low.
            if (brakeCfg.enableAbs && effServiceBrake > 0.1f && !handbrakeActive &&
                wheels[i].grounded && std::fabs(forwardSpeed) > 2.0f &&
                std::fabs(wheels[i].slipRatio) > brakeCfg.absSlipThreshold)
            {
                tBrake *= 0.72f;
                wheels[i].absActive = true;
            }
            wheels[i].brakeTorque = tBrake;
        }
    }
}
