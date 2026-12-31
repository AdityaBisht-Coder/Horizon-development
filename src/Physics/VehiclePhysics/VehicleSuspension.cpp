#include "horizon/Physics/VehiclePhysics/VehicleSuspension.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    void VehicleSuspension::updateWheel(
        const WheelMountConfig& cfg,
        VehicleWheelState& state,
        const Vec3& attachWorld,
        const Vec3& downDirWorld,
        float dt,
        std::uint64_t ignoreEntityId,
        const IVehicleSurfaceQuery& surface
    ) noexcept
    {
        state.worldAttachPoint = attachWorld;
        state.prevCompression = state.compression;
        state.antiRollForce = 0.0f;

        const float minLen = std::max(0.04f, cfg.suspensionRestLength - cfg.suspensionMaxCompression);
        const float maxLen = cfg.suspensionRestLength + cfg.suspensionMaxExtension;
        const float maxRayLen = maxLen + cfg.radius;

        SurfaceHit hit;
        if (!surface.raycast(attachWorld, downDirWorld, maxRayLen, ignoreEntityId, hit) || !hit.hit)
        {
            state.grounded = false;
            state.contactEntityId = 0;
            state.suspensionLength = maxLen;
            state.compression = -cfg.suspensionMaxExtension;
            state.compressionVelocity = 0.0f;
            state.suspensionForce = 0.0f;
            state.normalLoad = 0.0f;
            state.worldHubPosition = attachWorld + downDirWorld * maxLen;
            state.contactPoint = state.worldHubPosition + downDirWorld * cfg.radius;
            state.contactNormal = -downDirWorld;
            return;
        }

        const float rawLen = hit.distance - cfg.radius;
        state.grounded = true;
        state.contactEntityId = hit.entityId;
        state.contactPoint = hit.point;
        state.contactNormal = hit.normal.normalized();

        // Clamp wheel travel cleanly within physical bump & droop stops.
        float bumpStopForce = 0.0f;
        if (rawLen < minLen)
        {
            const float overshoot = minLen - rawLen;
            bumpStopForce = overshoot * cfg.springStiffness * 4.5f;
        }
        state.suspensionLength = std::clamp(rawLen, minLen, maxLen);
        state.worldHubPosition = attachWorld + downDirWorld * state.suspensionLength;
        state.compression = cfg.suspensionRestLength - rawLen; // positive when compressed

        if (dt > 1e-5f)
            state.compressionVelocity = (state.compression - state.prevCompression) / dt;
        else
            state.compressionVelocity = 0.0f;

        const float springF = std::max(0.0f, state.compression) * cfg.springStiffness;
        const float dampCoeff = (state.compressionVelocity >= 0.0f) ? cfg.compressionDamping : cfg.reboundDamping;
        const float damperF = state.compressionVelocity * dampCoeff;

        // Suspension only pushes away from the road surface (never glues the car downward).
        const float totalF = std::max(0.0f, springF + damperF + bumpStopForce);
        state.suspensionForce = std::min(totalF, cfg.springStiffness * 0.9f + 25000.0f);
        state.normalLoad = state.suspensionForce;
    }

    void VehicleSuspension::applyAntiRollPair(
        const WheelMountConfig& cfgL,
        const WheelMountConfig& cfgR,
        VehicleWheelState& stateL,
        VehicleWheelState& stateR
    ) noexcept
    {
        if (!stateL.grounded && !stateR.grounded) return;
        const float k = 0.5f * (cfgL.antiRollStiffness + cfgR.antiRollStiffness);
        if (k <= 0.0f) return;

        // Difference in normalized travel: positive pushes down more on the more-compressed wheel.
        const float travelL = stateL.grounded ? std::max(0.0f, stateL.compression) : 0.0f;
        const float travelR = stateR.grounded ? std::max(0.0f, stateR.compression) : 0.0f;
        const float antiRoll = (travelL - travelR) * k;

        if (stateL.grounded)
        {
            stateL.antiRollForce = antiRoll;
            stateL.suspensionForce = std::max(0.0f, stateL.suspensionForce + antiRoll);
            stateL.normalLoad = stateL.suspensionForce;
        }
        if (stateR.grounded)
        {
            stateR.antiRollForce = -antiRoll;
            stateR.suspensionForce = std::max(0.0f, stateR.suspensionForce - antiRoll);
            stateR.normalLoad = stateR.suspensionForce;
        }
    }
}
