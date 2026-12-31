#include "horizon/Physics/VehiclePhysics/VehicleTire.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    float VehicleTire::magicFormula(float slip, float B, float C, float D, float E) noexcept
    {
        const float bx = B * slip;
        return D * std::sin(C * std::atan(bx - E * (bx - std::atan(bx))));
    }

    TireForceResult VehicleTire::computeForces(
        const TireConfig& tireCfg,
        const WheelMountConfig& wheelCfg,
        const VehicleWheelState& wheelState,
        const Vec3& wheelForwardWorld,
        const Vec3& wheelRightWorld,
        const Vec3& contactPointVelocity,
        bool handbrakeActive,
        float surfaceFrictionMultiplier
    ) noexcept
    {
        TireForceResult res{};
        if (!wheelState.grounded || wheelState.normalLoad <= 1e-2f) return res;

        const float Fz = wheelState.normalLoad;
        const float vLong = contactPointVelocity.dot(wheelForwardWorld);
        const float vLat = contactPointVelocity.dot(wheelRightWorld);
        const float vWheel = wheelState.angularVelocity * wheelCfg.radius;

        // Low-speed regularized denominators prevent oscillation or blow-up near standstill.
        const float denomLong = std::max({ std::fabs(vLong), std::fabs(vWheel), tireCfg.lowSpeedRegularization });
        const float denomLat = std::max(std::fabs(vLong), tireCfg.lowSpeedRegularization);

        const float slipRatio = std::clamp((vWheel - vLong) / denomLong, -2.0f, 2.0f);
        const float slipAngle = std::atan2(vLat, denomLat);

        res.slipRatio = slipRatio;
        res.slipAngleRad = slipAngle;

        // Load sensitivity: heavier normal load slightly lowers mu (enabling realistic weight-transfer balance).
        const float loadRatio = (Fz / tireCfg.nominalLoad) - 1.0f;
        const float muScale = std::clamp(1.0f - tireCfg.loadSensitivity * loadRatio, 0.70f, 1.18f) *
                              std::max(0.1f, surfaceFrictionMultiplier);

        const float muLong = tireCfg.peakGripLong * muScale;
        float muLat = tireCfg.peakGripLat * muScale;
        if (handbrakeActive && wheelCfg.handbrakeAffected)
        {
            muLat *= tireCfg.handbrakeGripFactor;
        }

        const float FxMax = Fz * muLong;
        const float FyMax = Fz * muLat;

        // Pacejka-style Magic Formula curves (normalized D=1 multiplied by max peak force).
        float Fx = magicFormula(slipRatio, tireCfg.pacejkaBLong, tireCfg.pacejkaCLong, 1.0f, tireCfg.pacejkaELong) * FxMax;
        // Lateral force opposes lateral velocity / slip angle.
        float Fy = -magicFormula(slipAngle, tireCfg.pacejkaBLat, tireCfg.pacejkaCLat, 1.0f, tireCfg.pacejkaELat) * FyMax;

        // Smooth low-speed rolling resistance opposing forward motion.
        if (std::fabs(vLong) > 0.05f)
        {
            Fx -= std::copysign(tireCfg.rollingResistance * Fz * std::clamp(std::fabs(vLong) / 0.8f, 0.0f, 1.0f), vLong);
        }

        // Combined friction-ellipse constraint: prevents impossible simultaneous peak braking + cornering.
        const float nx = (FxMax > 1e-3f) ? (Fx / FxMax) : 0.0f;
        const float ny = (FyMax > 1e-3f) ? (Fy / FyMax) : 0.0f;
        const float combinedSq = nx * nx + ny * ny;
        if (combinedSq > 1.0f)
        {
            const float invMag = 1.0f / std::sqrt(combinedSq);
            Fx *= invMag;
            Fy *= invMag;
        }

        res.longForce = Fx;
        res.latForce = Fy;
        res.worldForce = wheelForwardWorld * Fx + wheelRightWorld * Fy;
        return res;
    }
}
