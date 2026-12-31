#include "horizon/Physics/VehiclePhysics/VehicleWheel.hpp"

namespace horizon
{
    void VehicleWheelState::reset(const WheelMountConfig& cfg) noexcept
    {
        grounded = false;
        contactEntityId = 0;
        contactPoint = Vec3(0.0f, 0.0f, 0.0f);
        contactNormal = Vec3(0.0f, 1.0f, 0.0f);
        worldAttachPoint = Vec3(0.0f, 0.0f, 0.0f);
        worldHubPosition = Vec3(0.0f, 0.0f, 0.0f);
        lastForceDir = Vec3(0.0f, 0.0f, 0.0f);

        suspensionLength = cfg.suspensionRestLength;
        compression = 0.0f;
        prevCompression = 0.0f;
        compressionVelocity = 0.0f;
        suspensionForce = 0.0f;
        antiRollForce = 0.0f;
        normalLoad = 0.0f;

        steerAngleRad = 0.0f;
        angularVelocity = 0.0f;
        spinAngleRad = 0.0f;

        slipRatio = 0.0f;
        slipAngleRad = 0.0f;
        longForce = 0.0f;
        latForce = 0.0f;
        driveTorque = 0.0f;
        brakeTorque = 0.0f;
        isLocked = false;
        absActive = false;
    }
}
