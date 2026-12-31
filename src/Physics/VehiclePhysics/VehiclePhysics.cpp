#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace horizon
{
    VehiclePhysics::VehiclePhysics()
        : config(VehicleConfig::defaultRoadCarConfig())
    {
        configure(config, 0);
    }

    VehiclePhysics::VehiclePhysics(const VehicleConfig& cfg, std::uint64_t ownerEntityId)
    {
        configure(cfg, ownerEntityId);
    }

    void VehiclePhysics::configure(const VehicleConfig& cfg, std::uint64_t ownerEntityId) noexcept
    {
        config = cfg;
        config.sanitize();
        ownerId = ownerEntityId;
        body.configure(config);
        drivetrain.reset(config.drivetrain);
        for (int i = 0; i < 4; ++i) wheels[i].reset(config.wheels[i]);
        centerSteerRad = 0.0f;
        accumulator = 0.0f;
        simTime = 0.0;
        lastStepCpuMs = 0.0;
        hadCollisionLastStep = false;
    }

    void VehiclePhysics::reset(const Vec3& worldPos, const Quat& worldRot) noexcept
    {
        body.reset(worldPos, worldRot);
        drivetrain.reset(config.drivetrain);
        for (int i = 0; i < 4; ++i) wheels[i].reset(config.wheels[i]);
        inputs = VehicleInputs{};
        centerSteerRad = 0.0f;
        accumulator = 0.0f;
        simTime = 0.0;
        hadCollisionLastStep = false;
    }

    void VehiclePhysics::setInputs(const VehicleInputs& newInputs) noexcept
    {
        inputs.throttle = std::clamp(std::isfinite(newInputs.throttle) ? newInputs.throttle : 0.0f, 0.0f, 1.0f);
        inputs.brake = std::clamp(std::isfinite(newInputs.brake) ? newInputs.brake : 0.0f, 0.0f, 1.0f);
        inputs.steer = std::clamp(std::isfinite(newInputs.steer) ? newInputs.steer : 0.0f, -1.0f, 1.0f);
        inputs.handbrake = newInputs.handbrake;
    }

    void VehiclePhysics::setFixedTimeStep(float dt) noexcept
    {
        if (std::isfinite(dt) && dt >= 1.0f / 480.0f && dt <= 1.0f / 30.0f) fixedDt = dt;
    }

    void VehiclePhysics::setMaxSubSteps(int maxSteps) noexcept
    {
        maxSubSteps = std::clamp(maxSteps, 1, 16);
    }

    void VehiclePhysics::setGuardrailSegments(std::vector<VehicleWallSegment> segments)
    {
        guardrails = std::move(segments);
    }

    void VehiclePhysics::clearGuardrailSegments() noexcept { guardrails.clear(); }

    void VehiclePhysics::setStaticBoxes(std::vector<VehicleStaticBox> boxes)
    {
        staticBoxes = std::move(boxes);
    }

    void VehiclePhysics::clearStaticBoxes() noexcept { staticBoxes.clear(); }

    void VehiclePhysics::updateSteering(float dt) noexcept
    {
        const float speed = body.getLinearVelocity().length();
        const float speedScale = 1.0f / (1.0f + speed * config.steering.speedSensitivity);
        const float maxSteerRad = toRadians(config.steering.maxSteerAngleDeg * speedScale);
        // Horizon yaw convention: +Y CCW -> positive steer angle turns left, inputs.steer = +1 means steer right.
        const float targetRad = -inputs.steer * maxSteerRad;
        const float rateRad = toRadians((std::fabs(inputs.steer) > 0.05f) ? config.steering.steerRateDegPerSec : config.steering.returnRateDegPerSec);
        const float diff = targetRad - centerSteerRad;
        const float maxDelta = rateRad * dt;
        if (std::fabs(diff) <= maxDelta) centerSteerRad = targetRad;
        else centerSteerRad += std::copysign(maxDelta, diff);

        // Ackermann steering geometry: inner front wheel turns sharper than outer front wheel.
        float leftRad = centerSteerRad;
        float rightRad = centerSteerRad;
        if (config.steering.enableAckermann && std::fabs(centerSteerRad) > 1e-4f)
        {
            const float L = config.steering.wheelbase;
            const float halfT = config.steering.trackWidth * 0.5f;
            const float turnRadius = L / std::tan(std::fabs(centerSteerRad));
            const float inner = std::atan(L / std::max(0.4f, turnRadius - halfT));
            const float outer = std::atan(L / (turnRadius + halfT));
            if (centerSteerRad > 0.0f) { leftRad = inner; rightRad = outer; } // turning left
            else { leftRad = -outer; rightRad = -inner; }                    // turning right
        }

        for (int i = 0; i < 4; ++i)
        {
            if (config.wheels[i].isFront)
                wheels[i].steerAngleRad = config.wheels[i].isLeft ? leftRad : rightRad;
            else
                wheels[i].steerAngleRad = 0.0f;
        }
    }

    int VehiclePhysics::update(float frameDt, const IVehicleSurfaceQuery& surface)
    {
        if (!isActive || frameDt <= 0.0f) return 0;
        const float clamped = std::min(frameDt, fixedDt * static_cast<float>(maxSubSteps));
        accumulator += clamped;
        int steps = 0;
        while (accumulator >= fixedDt && steps < maxSubSteps)
        {
            stepFixed(fixedDt, surface);
            accumulator -= fixedDt;
            ++steps;
        }
        return steps;
    }

    void VehiclePhysics::stepFixed(float dt, const IVehicleSurfaceQuery& surface)
    {
        const auto t0 = std::chrono::steady_clock::now();
        hadCollisionLastStep = false;

        body.capturePreviousState();
        body.clearAccumulators();

        updateSteering(dt);

        const Vec3 up = body.getUp();
        const Vec3 down = -up;
        const Vec3 fwd = body.getForward();
        const float forwardSpeed = body.getLinearVelocity().dot(fwd);

        // 1. Update independent four-wheel suspension raycasts.
        for (int i = 0; i < 4; ++i)
        {
            const Vec3 attachW = body.localToWorldPoint(config.wheels[i].attachmentLocal);
            VehicleSuspension::updateWheel(config.wheels[i], wheels[i], attachW, down, dt, ownerId, surface);
        }

        // 2. Apply anti-roll bars between front (0,1) and rear (2,3) axle pairs.
        VehicleSuspension::applyAntiRollPair(config.wheels[0], config.wheels[1], wheels[0], wheels[1]);
        VehicleSuspension::applyAntiRollPair(config.wheels[2], config.wheels[3], wheels[2], wheels[3]);

        // 3. Apply suspension forces at each wheel attachment point (naturally produces pitch, roll & weight transfer!).
        for (int i = 0; i < 4; ++i)
        {
            if (!wheels[i].grounded) continue;
            const Vec3 suspForce = wheels[i].contactNormal * wheels[i].suspensionForce;
            body.addForceAtPoint(suspForce, wheels[i].worldAttachPoint);
        }

        // 4. Drivetrain, gearbox, clutch, service brakes, handbrake & ABS-ready torque modulation.
        drivetrain.update(config.drivetrain, config.brakes, config.wheels, wheels,
                          inputs.throttle, inputs.brake, inputs.handbrake, forwardSpeed, dt);

        // 5. Tire slip & Pacejka Magic Formula forces (with friction ellipse) + wheel angular dynamics.
        for (int i = 0; i < 4; ++i)
        {
            auto& w = wheels[i];
            const auto& wc = config.wheels[i];
            const float cs = std::cos(w.steerAngleRad);
            const float sn = std::sin(w.steerAngleRad);
            const Vec3 localWheelFwd(-sn, 0.0f, -cs); // +steerAngle rotates -Z toward -X (left)
            const Vec3 localWheelRight(cs, 0.0f, -sn);
            Vec3 wFwd = body.localToWorldDirection(localWheelFwd);
            Vec3 wRight = body.localToWorldDirection(localWheelRight);

            if (w.grounded)
            {
                // Project wheel tangent axes onto road contact plane.
                wFwd = (wFwd - w.contactNormal * wFwd.dot(w.contactNormal)).normalized();
                wRight = wFwd.cross(w.contactNormal).normalized();
                if (wRight.dot(body.getRight()) < 0.0f) wRight = -wRight;

                const Vec3 contactVel = body.pointVelocity(w.contactPoint);
                const TireForceResult tf = VehicleTire::computeForces(
                    config.tire, wc, w, wFwd, wRight, contactVel, inputs.handbrake, 1.0f);

                w.longForce = tf.longForce;
                w.latForce = tf.latForce;
                w.slipRatio = tf.slipRatio;
                w.slipAngleRad = tf.slipAngleRad;
                w.lastForceDir = tf.worldForce;

                // Apply tire force at chassis-relative height closer to road to match real roll center while preserving weight transfer.
                const Vec3 forcePt = w.contactPoint;
                body.addForceAtPoint(tf.worldForce, forcePt);

                // Integrate wheel spin angular velocity: I * dw/dt = T_drive - F_long * r - sign(w) * T_brake.
                const float reactionTorque = tf.longForce * wc.radius;
                float netTorque = w.driveTorque - reactionTorque;
                const float signOmega = (std::fabs(w.angularVelocity) > 0.05f) ? std::copysign(1.0f, w.angularVelocity) : 0.0f;
                const float brakeStopTorque = (w.brakeTorque > 0.0f && signOmega == 0.0f)
                    ? std::clamp(netTorque, -w.brakeTorque, w.brakeTorque)
                    : signOmega * w.brakeTorque;
                netTorque -= brakeStopTorque;
                const float prevOmega = w.angularVelocity;
                w.angularVelocity += (netTorque / wc.wheelInertia) * dt;
                if (w.brakeTorque > 0.0f && prevOmega * w.angularVelocity < 0.0f && std::fabs(w.driveTorque) < w.brakeTorque)
                {
                    w.angularVelocity = 0.0f;
                    w.isLocked = true;
                }
                else
                {
                    w.isLocked = (inputs.handbrake && wc.handbrakeAffected) || (std::fabs(w.angularVelocity) < 0.1f && w.brakeTorque > 200.0f);
                }
            }
            else
            {
                w.longForce = 0.0f;
                w.latForce = 0.0f;
                w.slipRatio = 0.0f;
                w.slipAngleRad = 0.0f;
                w.lastForceDir = Vec3(0.0f, 0.0f, 0.0f);
                float freeNet = w.driveTorque;
                if (w.brakeTorque > 0.0f && std::fabs(w.angularVelocity) > 0.01f)
                    freeNet -= std::copysign(w.brakeTorque, w.angularVelocity);
                w.angularVelocity += (freeNet / wc.wheelInertia) * dt;
            }
            w.angularVelocity = std::clamp(w.angularVelocity, -160.0f, 260.0f);
            w.spinAngleRad = std::fmod(w.spinAngleRad + w.angularVelocity * dt, 2.0f * kPi);
        }

        // 6. Aerodynamic drag & downforce.
        const Vec3 vel = body.getLinearVelocity();
        const float speedSq = vel.lengthSquared();
        if (speedSq > 1e-4f)
        {
            const float speed = std::sqrt(speedSq);
            const float aeroQ = 0.5f * config.airDensity * speedSq;
            body.addForce((-vel / speed) * (aeroQ * config.aerodynamicDragCoeff * config.frontalArea));
            body.addForce(-up * (aeroQ * config.downforceCoeff));
        }

        // 7. Integrate 6-DOF chassis via semi-implicit Euler.
        body.integrate(dt);

        // 8. Guardrail & static obstacle collision response.
        resolveStaticEnvironmentCollisions();

        simTime += static_cast<double>(dt);
        lastStepCpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }

    void VehiclePhysics::applyBarrierImpulse(const Vec3& contactPt, const Vec3& wallNormal, float penetration,
                                             float restitution, float friction) noexcept
    {
        if (penetration > 0.0f)
        {
            body.setPosition(body.getPosition() + wallNormal * penetration);
        }
        const Vec3 vPt = body.pointVelocity(contactPt);
        const float vn = vPt.dot(wallNormal);
        if (vn >= 0.0f) return;

        const Vec3 r = contactPt - body.getCenterOfMassWorld();
        const Vec3 rCrossN = r.cross(wallNormal);
        const float denom = body.getInvMass() + body.multiplyInvInertiaWorld(rCrossN).cross(r).dot(wallNormal);
        if (denom <= 1e-6f) return;
        const float jn = -(1.0f + restitution) * vn / denom;
        body.addImpulseAtPoint(wallNormal * jn, contactPt);

        // Coulomb tangential friction impulse along wall/obstacle.
        const Vec3 vt = vPt - wallNormal * vn;
        const float vtLen = vt.length();
        if (vtLen > 1e-4f)
        {
            const Vec3 tDir = vt / vtLen;
            const Vec3 rCrossT = r.cross(tDir);
            const float tDenom = body.getInvMass() + body.multiplyInvInertiaWorld(rCrossT).cross(r).dot(tDir);
            if (tDenom > 1e-6f)
            {
                const float jt = std::clamp(-vtLen / tDenom, -jn * friction, jn * friction);
                body.addImpulseAtPoint(tDir * jt, contactPt);
            }
        }
        hadCollisionLastStep = true;
    }

    void VehiclePhysics::resolveStaticEnvironmentCollisions() noexcept
    {
        const Vec3 chassisCenter = body.localToWorldPoint(config.chassisColliderOffset);
        const float carRadius = std::max(config.chassisHalfExtents.x, 1.0f);

        // Guardrail segments (2D horizontal capsule/segment vs chassis side radius with height band check).
        for (const auto& seg : guardrails)
        {
            const float minY = std::min(seg.a.y, seg.b.y) - 0.8f;
            const float maxY = std::max(seg.a.y, seg.b.y) + seg.height;
            if (chassisCenter.y < minY || chassisCenter.y > maxY) continue;

            const Vec3 ab = seg.b - seg.a;
            const float abXZSq = ab.x * ab.x + ab.z * ab.z;
            if (abXZSq <= 1e-5f) continue;
            const float t = std::clamp(((chassisCenter.x - seg.a.x) * ab.x + (chassisCenter.z - seg.a.z) * ab.z) / abXZSq, 0.0f, 1.0f);
            const Vec3 closest = seg.a + ab * t;
            const float dx = chassisCenter.x - closest.x;
            const float dz = chassisCenter.z - closest.z;
            const float distSq = dx * dx + dz * dz;
            if (distSq >= carRadius * carRadius || distSq < 1e-8f) continue;
            const float dist = std::sqrt(distSq);
            const Vec3 n(dx / dist, 0.0f, dz / dist);
            applyBarrierImpulse(closest, n, carRadius - dist, seg.restitution, seg.friction);
        }

        // Static obstacle AABBs.
        const AABB carBox = AABB::fromCenterHalfExtents(chassisCenter, config.chassisHalfExtents);
        for (const auto& sb : staticBoxes)
        {
            if (sb.entityId != 0 && sb.entityId == ownerId) continue;
            if (!carBox.intersects(sb.box)) continue;
            const Vec3 diff = carBox.center() - sb.box.center();
            const Vec3 hA = carBox.halfExtents();
            const Vec3 hB = sb.box.halfExtents();
            const float ox = (hA.x + hB.x) - std::fabs(diff.x);
            const float oy = (hA.y + hB.y) - std::fabs(diff.y);
            const float oz = (hA.z + hB.z) - std::fabs(diff.z);
            if (ox <= 0.0f || oy <= 0.0f || oz <= 0.0f) continue;
            Vec3 n; float pen;
            if (ox <= oy && ox <= oz) { n = Vec3(diff.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f); pen = ox; }
            else if (oz <= oy) { n = Vec3(0.0f, 0.0f, diff.z >= 0.0f ? 1.0f : -1.0f); pen = oz; }
            else { n = Vec3(0.0f, diff.y >= 0.0f ? 1.0f : -1.0f, 0.0f); pen = oy; }
            applyBarrierImpulse(sb.box.center() + Vec3(0.0f, 0.0f, 0.0f), n, pen, sb.restitution, sb.friction);
        }
    }

    float VehiclePhysics::getInterpolationAlpha() const noexcept
    {
        return (fixedDt > 1e-6f) ? std::clamp(accumulator / fixedDt, 0.0f, 1.0f) : 1.0f;
    }

    Vec3 VehiclePhysics::getInterpolatedPosition() const noexcept
    {
        return body.getInterpolatedPosition(getInterpolationAlpha());
    }

    Quat VehiclePhysics::getInterpolatedOrientation() const noexcept
    {
        return body.getInterpolatedOrientation(getInterpolationAlpha());
    }

    VehicleTelemetry VehiclePhysics::getTelemetry() const noexcept
    {
        VehicleTelemetry t{};
        t.position = body.getPosition();
        t.orientation = body.getOrientation();
        t.linearVelocity = body.getLinearVelocity();
        t.angularVelocity = body.getAngularVelocity();
        t.speedMs = t.linearVelocity.length();
        t.forwardSpeedMs = t.linearVelocity.dot(body.getForward());
        t.speedKmh = t.speedMs * 3.6f;
        t.engineRpm = drivetrain.getEngineRpm();
        t.currentGear = drivetrain.getDisplayGear();
        t.throttle = inputs.throttle;
        t.brake = inputs.brake;
        t.steerAngleDeg = toDegrees(centerSteerRad);
        t.fixedTimeStep = fixedDt;
        t.simulationTime = simTime;
        t.lastStepCpuMs = lastStepCpuMs;
        t.handbrake = inputs.handbrake;
        t.collisionOccurred = hadCollisionLastStep;
        int grounded = 0;
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[i] = wheels[i];
            if (wheels[i].grounded) ++grounded;
        }
        t.groundedWheelCount = grounded;
        return t;
    }

    void VehiclePhysics::collectDebugLines(std::vector<VehicleDebugLine>& outLines) const
    {
        // Chassis collision box (warm brass)
        const Vec3 hc = config.chassisHalfExtents;
        const Vec3 off = config.chassisColliderOffset;
        const Vec3 corners[8] = {
            body.localToWorldPoint(off + Vec3(-hc.x, -hc.y, -hc.z)),
            body.localToWorldPoint(off + Vec3( hc.x, -hc.y, -hc.z)),
            body.localToWorldPoint(off + Vec3( hc.x, -hc.y,  hc.z)),
            body.localToWorldPoint(off + Vec3(-hc.x, -hc.y,  hc.z)),
            body.localToWorldPoint(off + Vec3(-hc.x,  hc.y, -hc.z)),
            body.localToWorldPoint(off + Vec3( hc.x,  hc.y, -hc.z)),
            body.localToWorldPoint(off + Vec3( hc.x,  hc.y,  hc.z)),
            body.localToWorldPoint(off + Vec3(-hc.x,  hc.y,  hc.z))
        };
        constexpr int edges[12][2] = {
            {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
        };
        const Vec3 colBox(0.77f, 0.61f, 0.31f);
        for (auto& e : edges) outLines.push_back({ corners[e[0]], corners[e[1]], colBox });

        // Center-of-mass cross (bright red/orange)
        const Vec3 com = body.getCenterOfMassWorld();
        const Vec3 colCom(1.0f, 0.35f, 0.25f);
        outLines.push_back({ com - Vec3(0.25f, 0, 0), com + Vec3(0.25f, 0, 0), colCom });
        outLines.push_back({ com - Vec3(0, 0.25f, 0), com + Vec3(0, 0.25f, 0), colCom });
        outLines.push_back({ com - Vec3(0, 0, 0.25f), com + Vec3(0, 0, 0.25f), colCom });

        // Suspension rays, contact ticks & tire force arrows
        for (int i = 0; i < 4; ++i)
        {
            const auto& w = wheels[i];
            const Vec3 colRay = w.grounded ? Vec3(0.25f, 0.90f, 0.45f) : Vec3(0.95f, 0.25f, 0.25f);
            outLines.push_back({ w.worldAttachPoint, w.worldHubPosition, colRay });
            if (w.grounded)
            {
                outLines.push_back({ w.worldHubPosition, w.contactPoint, Vec3(0.90f, 0.90f, 0.90f) });
                outLines.push_back({ w.contactPoint, w.contactPoint + w.lastForceDir * 0.00045f, Vec3(0.30f, 0.72f, 1.0f) });
            }
        }
    }

    bool VehiclePhysics::resolveVehiclePairCollision(VehiclePhysics& a, VehiclePhysics& b) noexcept
    {
        const Vec3 cA = a.body.localToWorldPoint(a.config.chassisColliderOffset);
        const Vec3 cB = b.body.localToWorldPoint(b.config.chassisColliderOffset);
        const float rA = std::max(a.config.chassisHalfExtents.x, a.config.chassisHalfExtents.z * 0.65f);
        const float rB = std::max(b.config.chassisHalfExtents.x, b.config.chassisHalfExtents.z * 0.65f);
        const Vec3 diff = cB - cA;
        const float distSq = diff.lengthSquared();
        const float sumR = rA + rB;
        if (distSq >= sumR * sumR || distSq < 1e-8f) return false;
        const float dist = std::sqrt(distSq);
        const Vec3 n = diff / dist;
        const float pen = sumR - dist;
        const float invSum = a.body.getInvMass() + b.body.getInvMass();
        if (invSum <= 0.0f) return false;
        a.body.setPosition(a.body.getPosition() - n * (pen * (a.body.getInvMass() / invSum)));
        b.body.setPosition(b.body.getPosition() + n * (pen * (b.body.getInvMass() / invSum)));
        const Vec3 contactPt = cA + n * rA;
        const Vec3 relV = b.body.pointVelocity(contactPt) - a.body.pointVelocity(contactPt);
        const float vn = relV.dot(n);
        if (vn < 0.0f)
        {
            const float e = std::min(a.config.collisionRestitution, b.config.collisionRestitution);
            const float j = -(1.0f + e) * vn / invSum;
            a.body.addImpulseAtPoint(-n * j, contactPt);
            b.body.addImpulseAtPoint(n * j, contactPt);
        }
        return true;
    }

    bool PhysicsWorldSurfaceQuery::raycast(
        const Vec3& origin,
        const Vec3& direction,
        float maxDistance,
        std::uint64_t ignoreEntityId,
        SurfaceHit& outHit
    ) const
    {
        Ray ray(origin, direction);
        RaycastHit hit{};
        const bool ok = useMeshes
            ? physics.raycastMeshes(world, ray, hit, ignoreEntityId, maxDistance, 0xFFFFFFFFu)
            : physics.raycast(world, ray, hit, ignoreEntityId, maxDistance, 0xFFFFFFFFu);
        if (!ok) return false;
        outHit.hit = true;
        outHit.distance = hit.distance;
        outHit.point = hit.point;
        outHit.normal = hit.normal;
        outHit.entityId = hit.objectId;
        outHit.frictionMultiplier = 1.0f;
        return true;
    }
}
