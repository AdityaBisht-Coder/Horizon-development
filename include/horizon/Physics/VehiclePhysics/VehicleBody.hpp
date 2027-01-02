/**
 * @file VehicleBody.hpp
 * @brief 6-DOF rigid chassis state for the built-in 120 Hz vehicle physics backend.
 */
#pragma once

#include "horizon/Animation/AnimationSystem.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"

namespace horizon
{
    // 6-DOF rigid-body chassis with semi-implicit Euler integration, world-space inertia tensor,
    // quaternion orientation, and previous-state snapshot for frame-rate-independent interpolation.
    /// @brief Public class VehicleBody declared in VehicleBody.hpp.
    class VehicleBody
    {
    public:
        void configure(const VehicleConfig& cfg) noexcept;
        void reset(const Vec3& worldPos, const Quat& worldRot) noexcept;

        void clearAccumulators() noexcept;
        void addForce(const Vec3& worldForce) noexcept;
        void addTorque(const Vec3& worldTorque) noexcept;
        void addForceAtPoint(const Vec3& worldForce, const Vec3& worldPoint) noexcept;
        void addImpulseAtPoint(const Vec3& worldImpulse, const Vec3& worldPoint) noexcept;

        void capturePreviousState() noexcept;
        void integrate(float dt) noexcept;

        [[nodiscard]] Vec3 getPosition() const noexcept { return position; }
        [[nodiscard]] const Quat& getOrientation() const noexcept { return orientation; }
        [[nodiscard]] Vec3 getLinearVelocity() const noexcept { return linearVelocity; }
        [[nodiscard]] Vec3 getAngularVelocity() const noexcept { return angularVelocity; }
        [[nodiscard]] float getMass() const noexcept { return mass; }
        [[nodiscard]] float getInvMass() const noexcept { return invMass; }
        [[nodiscard]] const Vec3& getCenterOfMassLocal() const noexcept { return comLocal; }
        [[nodiscard]] Vec3 getCenterOfMassWorld() const noexcept;
        [[nodiscard]] Vec3 getLocalInertiaDiagonal() const noexcept { return inertiaDiag; }

        void setPosition(const Vec3& p) noexcept;
        void setOrientation(const Quat& q) noexcept;
        void setLinearVelocity(const Vec3& v) noexcept { linearVelocity = v; }
        void setAngularVelocity(const Vec3& w) noexcept { angularVelocity = w; }

        [[nodiscard]] Vec3 localToWorldPoint(const Vec3& localPoint) const noexcept;
        [[nodiscard]] Vec3 localToWorldDirection(const Vec3& localDir) const noexcept;
        [[nodiscard]] Vec3 worldToLocalDirection(const Vec3& worldDir) const noexcept;
        [[nodiscard]] Vec3 pointVelocity(const Vec3& worldPoint) const noexcept;

        [[nodiscard]] Vec3 getForward() const noexcept; // Horizon forward is local -Z
        [[nodiscard]] Vec3 getRight() const noexcept;   // Horizon right is local +X
        [[nodiscard]] Vec3 getUp() const noexcept;      // Horizon up is local +Y

        [[nodiscard]] Vec3 getInterpolatedPosition(float alpha) const noexcept;
        [[nodiscard]] Quat getInterpolatedOrientation(float alpha) const noexcept;

        // Apply world-space inverse inertia tensor to a vector (R * I^-1 * R^T * v).
        [[nodiscard]] Vec3 multiplyInvInertiaWorld(const Vec3& worldVec) const noexcept;

    private:
        Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
        Quat orientation{};
        Vec3 linearVelocity = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 angularVelocity = Vec3(0.0f, 0.0f, 0.0f);

        Vec3 prevPosition = Vec3(0.0f, 0.0f, 0.0f);
        Quat prevOrientation{};

        Vec3 forceAccum = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 torqueAccum = Vec3(0.0f, 0.0f, 0.0f);

        Vec3 comLocal = Vec3(0.0f, 0.42f, -0.05f);
        Vec3 inertiaDiag = Vec3(2200.0f, 2600.0f, 750.0f);
        Vec3 invInertiaDiag = Vec3(1.0f / 2200.0f, 1.0f / 2600.0f, 1.0f / 750.0f);
        float mass = 1420.0f;
        float invMass = 1.0f / 1420.0f;
        float linearDamping = 0.02f;
        float angularDamping = 0.12f;
        float gravityMag = 9.81f;
    };
}
