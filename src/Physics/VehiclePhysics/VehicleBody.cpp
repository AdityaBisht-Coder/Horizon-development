#include "horizon/Physics/VehiclePhysics/VehicleBody.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    namespace
    {
        Quat quatMul(const Quat& a, const Quat& b) noexcept
        {
            return Quat{
                a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
            };
        }

        Quat quatConjugate(const Quat& q) noexcept
        {
            return Quat{ -q.x, -q.y, -q.z, q.w };
        }

        Vec3 rotateVec(const Quat& q, const Vec3& v) noexcept
        {
            const Vec3 u(q.x, q.y, q.z);
            const Vec3 t = u.cross(v) * 2.0f;
            return v + t * q.w + u.cross(t);
        }
    }

    void VehicleBody::configure(const VehicleConfig& cfg) noexcept
    {
        mass = std::max(50.0f, cfg.mass);
        invMass = 1.0f / mass;
        comLocal = cfg.centerOfMassLocal;
        linearDamping = std::clamp(cfg.linearDamping, 0.0f, 2.0f);
        angularDamping = std::clamp(cfg.angularDamping, 0.0f, 5.0f);
        gravityMag = std::max(0.0f, cfg.gravity);

        // Solid box inertia tensor (with realistic slight central mass concentration for sports car feel).
        const float w = cfg.chassisHalfExtents.x * 2.0f;
        const float h = cfg.chassisHalfExtents.y * 2.0f;
        const float l = cfg.chassisHalfExtents.z * 2.0f;
        const float factor = mass / 12.0f;
        inertiaDiag.x = std::max(50.0f, factor * (h * h + l * l)); // Pitch
        inertiaDiag.y = std::max(50.0f, factor * (w * w + l * l)); // Yaw
        inertiaDiag.z = std::max(50.0f, factor * (w * w + h * h)); // Roll
        invInertiaDiag = Vec3(1.0f / inertiaDiag.x, 1.0f / inertiaDiag.y, 1.0f / inertiaDiag.z);
    }

    void VehicleBody::reset(const Vec3& worldPos, const Quat& worldRot) noexcept
    {
        position = worldPos;
        orientation = worldRot.normalized();
        prevPosition = position;
        prevOrientation = orientation;
        linearVelocity = Vec3(0.0f, 0.0f, 0.0f);
        angularVelocity = Vec3(0.0f, 0.0f, 0.0f);
        clearAccumulators();
    }

    void VehicleBody::clearAccumulators() noexcept
    {
        forceAccum = Vec3(0.0f, 0.0f, 0.0f);
        torqueAccum = Vec3(0.0f, 0.0f, 0.0f);
    }

    void VehicleBody::addForce(const Vec3& worldForce) noexcept
    {
        if (worldForce.isFinite()) forceAccum += worldForce;
    }

    void VehicleBody::addTorque(const Vec3& worldTorque) noexcept
    {
        if (worldTorque.isFinite()) torqueAccum += worldTorque;
    }

    void VehicleBody::addForceAtPoint(const Vec3& worldForce, const Vec3& worldPoint) noexcept
    {
        if (!worldForce.isFinite() || !worldPoint.isFinite()) return;
        forceAccum += worldForce;
        const Vec3 r = worldPoint - getCenterOfMassWorld();
        torqueAccum += r.cross(worldForce);
    }

    void VehicleBody::addImpulseAtPoint(const Vec3& worldImpulse, const Vec3& worldPoint) noexcept
    {
        if (!worldImpulse.isFinite() || !worldPoint.isFinite()) return;
        linearVelocity += worldImpulse * invMass;
        const Vec3 r = worldPoint - getCenterOfMassWorld();
        angularVelocity += multiplyInvInertiaWorld(r.cross(worldImpulse));
    }

    void VehicleBody::capturePreviousState() noexcept
    {
        prevPosition = position;
        prevOrientation = orientation;
    }

    void VehicleBody::integrate(float dt) noexcept
    {
        if (dt <= 0.0f) return;

        // Apply gravity at COM (zero torque).
        forceAccum.y -= mass * gravityMag;

        // Semi-implicit Euler: update velocities first, then integrate pose.
        linearVelocity += (forceAccum * invMass) * dt;
        angularVelocity += multiplyInvInertiaWorld(torqueAccum) * dt;

        // Exponential damping + finite safety clamps.
        const float linDamp = std::exp(-linearDamping * dt);
        const float angDamp = std::exp(-angularDamping * dt);
        linearVelocity *= linDamp;
        angularVelocity *= angDamp;

        constexpr float kMaxLinSpeed = 120.0f;
        constexpr float kMaxAngSpeed = 12.0f;
        if (linearVelocity.lengthSquared() > kMaxLinSpeed * kMaxLinSpeed)
            linearVelocity = linearVelocity.normalized() * kMaxLinSpeed;
        if (angularVelocity.lengthSquared() > kMaxAngSpeed * kMaxAngSpeed)
            angularVelocity = angularVelocity.normalized() * kMaxAngSpeed;

        // Advance world position relative to COM so orientation pivots naturally around center of mass.
        const Vec3 comBefore = getCenterOfMassWorld();
        const Vec3 newCom = comBefore + linearVelocity * dt;

        // Quaternion derivative: dq/dt = 0.5 * (w_x, w_y, w_z, 0) * q
        const Quat omegaQ{ angularVelocity.x, angularVelocity.y, angularVelocity.z, 0.0f };
        const Quat dq = quatMul(omegaQ, orientation);
        orientation.x += 0.5f * dt * dq.x;
        orientation.y += 0.5f * dt * dq.y;
        orientation.z += 0.5f * dt * dq.z;
        orientation.w += 0.5f * dt * dq.w;
        orientation = orientation.normalized();

        // Keep chassis origin locked consistently relative to updated COM.
        position = newCom - rotateVec(orientation, comLocal);
        clearAccumulators();
    }

    Vec3 VehicleBody::getCenterOfMassWorld() const noexcept
    {
        return position + rotateVec(orientation, comLocal);
    }

    void VehicleBody::setPosition(const Vec3& p) noexcept
    {
        position = p;
        prevPosition = p;
    }

    void VehicleBody::setOrientation(const Quat& q) noexcept
    {
        orientation = q.normalized();
        prevOrientation = orientation;
    }

    Vec3 VehicleBody::localToWorldPoint(const Vec3& localPoint) const noexcept
    {
        return position + rotateVec(orientation, localPoint);
    }

    Vec3 VehicleBody::localToWorldDirection(const Vec3& localDir) const noexcept
    {
        return rotateVec(orientation, localDir);
    }

    Vec3 VehicleBody::worldToLocalDirection(const Vec3& worldDir) const noexcept
    {
        return rotateVec(quatConjugate(orientation), worldDir);
    }

    Vec3 VehicleBody::pointVelocity(const Vec3& worldPoint) const noexcept
    {
        return linearVelocity + angularVelocity.cross(worldPoint - getCenterOfMassWorld());
    }

    Vec3 VehicleBody::getForward() const noexcept
    {
        return rotateVec(orientation, Vec3(0.0f, 0.0f, -1.0f)).normalized();
    }

    Vec3 VehicleBody::getRight() const noexcept
    {
        return rotateVec(orientation, Vec3(1.0f, 0.0f, 0.0f)).normalized();
    }

    Vec3 VehicleBody::getUp() const noexcept
    {
        return rotateVec(orientation, Vec3(0.0f, 1.0f, 0.0f)).normalized();
    }

    Vec3 VehicleBody::getInterpolatedPosition(float alpha) const noexcept
    {
        return Vec3::lerp(prevPosition, position, std::clamp(alpha, 0.0f, 1.0f));
    }

    Quat VehicleBody::getInterpolatedOrientation(float alpha) const noexcept
    {
        return Quat::slerp(prevOrientation, orientation, std::clamp(alpha, 0.0f, 1.0f));
    }

    Vec3 VehicleBody::multiplyInvInertiaWorld(const Vec3& worldVec) const noexcept
    {
        const Vec3 local = worldToLocalDirection(worldVec);
        const Vec3 scaled(local.x * invInertiaDiag.x, local.y * invInertiaDiag.y, local.z * invInertiaDiag.z);
        return localToWorldDirection(scaled);
    }
}
