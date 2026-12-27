#include "horizon/Physics/PhysicsWorld.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    namespace
    {
        float maxScaleComponent(const Vec3& s) noexcept
        {
            return std::max({ 0.05f, std::fabs(s.x), std::fabs(s.y), std::fabs(s.z) });
        }

        float worldSphereRadius(const GameObject& obj) noexcept
        {
            return std::max(0.05f, obj.getPhysics().radius * maxScaleComponent(obj.getTransform().scale));
        }

        Vec3 closestPointOnAABB(const Vec3& p, const AABB& box) noexcept
        {
            return Vec3(
                std::clamp(p.x, box.min.x, box.max.x),
                std::clamp(p.y, box.min.y, box.max.y),
                std::clamp(p.z, box.min.z, box.max.z)
            );
        }

        Vec3 closestPointOnSegment(const Vec3& p, const Vec3& a, const Vec3& b) noexcept
        {
            const Vec3 ab = b - a;
            const float lenSq = ab.lengthSquared();
            if (lenSq <= 1e-6f) return a;
            const float t = std::clamp((p - a).dot(ab) / lenSq, 0.0f, 1.0f);
            return a + ab * t;
        }

        void capsuleEndpoints(const World& world, const GameObject& obj, Vec3& outA, Vec3& outB, float& outRadius)
        {
            const Vec3 c = world.getWorldPosition(obj);
            const Vec3& s = obj.getTransform().scale;
            const float r = std::max(0.05f, obj.getPhysics().radius * std::max(std::fabs(s.x), std::fabs(s.z)));
            const float totalH = std::max(r * 2.0f, obj.getPhysics().height * std::fabs(s.y));
            const float halfSeg = std::max(0.0f, totalH * 0.5f - r);
            outA = Vec3(c.x, c.y - halfSeg, c.z);
            outB = Vec3(c.x, c.y + halfSeg, c.z);
            outRadius = r;
        }

        bool testSphereVsSphere(
            const Vec3& cA, float rA,
            const Vec3& cB, float rB,
            Vec3& outNormal, float& outPen
        )
        {
            const Vec3 diff = cB - cA;
            const float distSq = diff.lengthSquared();
            const float radSum = rA + rB;
            if (distSq >= radSum * radSum) return false;
            const float dist = std::sqrt(distSq);
            outNormal = dist > 1e-5f ? (diff / dist) : Vec3(0.0f, 1.0f, 0.0f);
            outPen = radSum - dist;
            return true;
        }

        bool testSphereVsAABB(
            const Vec3& cS, float rS,
            const AABB& box,
            Vec3& outNormal, float& outPen
        )
        {
            const Vec3 closest = closestPointOnAABB(cS, box);
            const Vec3 diff = closest - cS;
            const float distSq = diff.lengthSquared();
            if (distSq >= rS * rS) return false;
            const float dist = std::sqrt(distSq);
            if (dist > 1e-5f)
            {
                outNormal = diff / dist; // points from sphere A to box B
                outPen = rS - dist;
            }
            else
            {
                // Sphere center inside AABB: push out along nearest face.
                const Vec3 bc = box.center();
                const Vec3 bh = box.halfExtents();
                const Vec3 d = bc - cS;
                const float ox = bh.x - std::fabs(d.x);
                const float oy = bh.y - std::fabs(d.y);
                const float oz = bh.z - std::fabs(d.z);
                if (oy <= ox && oy <= oz) { outNormal = Vec3(0.0f, d.y >= 0.0f ? 1.0f : -1.0f, 0.0f); outPen = oy + rS; }
                else if (ox <= oz) { outNormal = Vec3(d.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f); outPen = ox + rS; }
                else { outNormal = Vec3(0.0f, 0.0f, d.z >= 0.0f ? 1.0f : -1.0f); outPen = oz + rS; }
            }
            return true;
        }

        bool testBoxVsBox(
            const AABB& boxA, const AABB& boxB,
            Vec3& outNormal, float& outPen
        )
        {
            if (!boxA.intersects(boxB)) return false;
            const Vec3 diff = boxB.center() - boxA.center();
            const Vec3 halfA = boxA.halfExtents();
            const Vec3 halfB = boxB.halfExtents();

            const float ox = (halfA.x + halfB.x) - std::fabs(diff.x);
            const float oy = (halfA.y + halfB.y) - std::fabs(diff.y);
            const float oz = (halfA.z + halfB.z) - std::fabs(diff.z);
            if (ox <= 0.0f || oy <= 0.0f || oz <= 0.0f) return false;

            if (oy <= ox && oy <= oz)
            {
                outNormal = Vec3(0.0f, diff.y >= 0.0f ? 1.0f : -1.0f, 0.0f);
                outPen = oy;
            }
            else if (ox <= oz)
            {
                outNormal = Vec3(diff.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f);
                outPen = ox;
            }
            else
            {
                outNormal = Vec3(0.0f, 0.0f, diff.z >= 0.0f ? 1.0f : -1.0f);
                outPen = oz;
            }
            return true;
        }

        bool intersectRaySphere(
            const Ray& ray, const Vec3& center, float radius,
            float& outT, Vec3& outNormal
        )
        {
            const Vec3 oc = ray.origin - center;
            const float b = oc.dot(ray.direction);
            const float c = oc.dot(oc) - radius * radius;
            const float disc = b * b - c;
            if (disc < 0.0f) return false;
            const float sqrtDisc = std::sqrt(disc);
            float t = -b - sqrtDisc;
            if (t < 0.0f) t = -b + sqrtDisc;
            if (t < 0.0f) return false;
            outT = t;
            outNormal = (ray.pointAt(t) - center).normalized();
            return true;
        }
    }

    void PhysicsWorld::resetAccumulator() noexcept
    {
        accumulator = 0.0f;
        lastEvents.clear();
    }

    AABB PhysicsWorld::computeWorldAABB(
        const World& world,
        const GameObject& object
    ) const
    {
        const Vec3 worldPos = world.getWorldPosition(object);
        const auto& scale = object.getTransform().scale;
        const auto& body = object.getPhysics();

        if (body.shape == ColliderShape::Sphere)
        {
            const float r = worldSphereRadius(object);
            return AABB::fromCenterHalfExtents(worldPos, Vec3(r, r, r));
        }
        if (body.shape == ColliderShape::Capsule)
        {
            Vec3 a, b;
            float r = 0.5f;
            capsuleEndpoints(world, object, a, b, r);
            return AABB(
                Vec3(worldPos.x - r, a.y - r, worldPos.z - r),
                Vec3(worldPos.x + r, b.y + r, worldPos.z + r)
            );
        }

        Vec3 halfExtents;
        if (body.autoBounds && object.getMesh() && object.getMesh()->getVertexCount() > 0)
        {
            const Vec3 meshHalf = object.getMesh()->getLocalBounds().halfExtents();
            halfExtents = Vec3(
                std::max(0.05f, std::fabs(meshHalf.x * scale.x)),
                std::max(0.05f, std::fabs(meshHalf.y * scale.y)),
                std::max(0.05f, std::fabs(meshHalf.z * scale.z))
            );
        }
        else
        {
            halfExtents = Vec3(
                std::max(0.05f, std::fabs(body.halfExtents.x * scale.x)),
                std::max(0.05f, std::fabs(body.halfExtents.y * scale.y)),
                std::max(0.05f, std::fabs(body.halfExtents.z * scale.z))
            );
        }
        return AABB::fromCenterHalfExtents(worldPos, halfExtents);
    }

    void PhysicsWorld::step(World& world, float deltaTime)
    {
        if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;

        accumulator += std::min(deltaTime, 0.1f);
        lastEvents.clear();

        int steps = 0;
        while (accumulator >= fixedTimeStep && steps < maxSubSteps)
        {
            fixedUpdate(world, fixedTimeStep);
            accumulator -= fixedTimeStep;
            ++steps;
        }
    }

    void PhysicsWorld::fixedUpdate(World& world, float fixedDt)
    {
        if (!std::isfinite(fixedDt) || fixedDt <= 0.0f) return;

        std::vector<GameObject*> bodies;
        bodies.reserve(world.getObjectCount());
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->isVisible() && obj->getPhysics().enabled)
            {
                bodies.push_back(obj.get());
            }
        }

        // 1. Integrate dynamic bodies.
        for (GameObject* obj : bodies)
        {
            PhysicsBody& body = obj->getPhysics();
            body.isGrounded = false;
            if (body.type != BodyType::Dynamic || body.isTrigger) continue;

            body.velocity += gravity * (body.gravityScale * fixedDt);
            obj->getTransform().position += body.velocity * fixedDt;
        }

        // 2. Narrowphase collision detection & response with layer masks.
        for (std::size_t i = 0; i < bodies.size(); ++i)
        {
            GameObject* objA = bodies[i];
            PhysicsBody& bodyA = objA->getPhysics();

            for (std::size_t j = i + 1; j < bodies.size(); ++j)
            {
                GameObject* objB = bodies[j];
                PhysicsBody& bodyB = objB->getPhysics();

                // Collision layer / mask check.
                if ((bodyA.layer & bodyB.mask) == 0u || (bodyB.layer & bodyA.mask) == 0u)
                {
                    continue;
                }

                const bool dynA = (bodyA.type == BodyType::Dynamic && !bodyA.isTrigger);
                const bool dynB = (bodyB.type == BodyType::Dynamic && !bodyB.isTrigger);
                if (!dynA && !dynB && !bodyA.isTrigger && !bodyB.isTrigger) continue;

                bool hit = false;
                Vec3 normal(0.0f, 1.0f, 0.0f);
                float penetration = 0.0f;

                const ColliderShape sA = bodyA.shape;
                const ColliderShape sB = bodyB.shape;

                if (sA == ColliderShape::Box && sB == ColliderShape::Box)
                {
                    hit = testBoxVsBox(computeWorldAABB(world, *objA), computeWorldAABB(world, *objB), normal, penetration);
                }
                else if (sA == ColliderShape::Sphere && sB == ColliderShape::Sphere)
                {
                    hit = testSphereVsSphere(
                        world.getWorldPosition(*objA), worldSphereRadius(*objA),
                        world.getWorldPosition(*objB), worldSphereRadius(*objB),
                        normal, penetration
                    );
                }
                else if (sA == ColliderShape::Sphere && sB == ColliderShape::Box)
                {
                    hit = testSphereVsAABB(
                        world.getWorldPosition(*objA), worldSphereRadius(*objA),
                        computeWorldAABB(world, *objB), normal, penetration
                    );
                }
                else if (sA == ColliderShape::Box && sB == ColliderShape::Sphere)
                {
                    hit = testSphereVsAABB(
                        world.getWorldPosition(*objB), worldSphereRadius(*objB),
                        computeWorldAABB(world, *objA), normal, penetration
                    );
                    normal = -normal;
                }
                else if (sA == ColliderShape::Capsule && sB == ColliderShape::Box)
                {
                    Vec3 capA, capB; float capR = 0.5f;
                    capsuleEndpoints(world, *objA, capA, capB, capR);
                    const AABB box = computeWorldAABB(world, *objB);
                    const Vec3 pOnSeg = closestPointOnSegment(box.center(), capA, capB);
                    hit = testSphereVsAABB(pOnSeg, capR, box, normal, penetration);
                }
                else if (sA == ColliderShape::Box && sB == ColliderShape::Capsule)
                {
                    Vec3 capA, capB; float capR = 0.5f;
                    capsuleEndpoints(world, *objB, capA, capB, capR);
                    const AABB box = computeWorldAABB(world, *objA);
                    const Vec3 pOnSeg = closestPointOnSegment(box.center(), capA, capB);
                    hit = testSphereVsAABB(pOnSeg, capR, box, normal, penetration);
                    normal = -normal;
                }
                else if (sA == ColliderShape::Capsule && sB == ColliderShape::Sphere)
                {
                    Vec3 capA, capB; float capR = 0.5f;
                    capsuleEndpoints(world, *objA, capA, capB, capR);
                    const Vec3 sc = world.getWorldPosition(*objB);
                    hit = testSphereVsSphere(
                        closestPointOnSegment(sc, capA, capB), capR,
                        sc, worldSphereRadius(*objB), normal, penetration
                    );
                }
                else if (sA == ColliderShape::Sphere && sB == ColliderShape::Capsule)
                {
                    Vec3 capA, capB; float capR = 0.5f;
                    capsuleEndpoints(world, *objB, capA, capB, capR);
                    const Vec3 sc = world.getWorldPosition(*objA);
                    hit = testSphereVsSphere(
                        sc, worldSphereRadius(*objA),
                        closestPointOnSegment(sc, capA, capB), capR, normal, penetration
                    );
                }
                else // Capsule vs Capsule
                {
                    Vec3 a0, a1, b0, b1; float rA = 0.5f, rB = 0.5f;
                    capsuleEndpoints(world, *objA, a0, a1, rA);
                    capsuleEndpoints(world, *objB, b0, b1, rB);
                    const Vec3 midA = (a0 + a1) * 0.5f;
                    const Vec3 pB = closestPointOnSegment(midA, b0, b1);
                    const Vec3 pA = closestPointOnSegment(pB, a0, a1);
                    hit = testSphereVsSphere(pA, rA, pB, rB, normal, penetration);
                }

                if (!hit) continue;

                const bool isTriggerPair = bodyA.isTrigger || bodyB.isTrigger;
                if (isTriggerPair)
                {
                    lastEvents.push_back(CollisionEvent{ objA->getId(), objB->getId(), true, normal, penetration });
                    continue;
                }

                const float invMassA = dynA ? (1.0f / std::max(0.01f, bodyA.mass)) : 0.0f;
                const float invMassB = dynB ? (1.0f / std::max(0.01f, bodyB.mass)) : 0.0f;
                const float invMassSum = invMassA + invMassB;
                if (invMassSum <= 0.0f) continue;

                const Vec3 correction = normal * (penetration / invMassSum);
                if (dynA)
                {
                    objA->getTransform().position -= correction * invMassA;
                    if (normal.y < -0.5f) bodyA.isGrounded = true;
                }
                if (dynB)
                {
                    objB->getTransform().position += correction * invMassB;
                    if (normal.y > 0.5f) bodyB.isGrounded = true;
                }

                const Vec3 relVel = bodyB.velocity - bodyA.velocity;
                const float velAlongNormal = relVel.dot(normal);
                if (velAlongNormal < 0.0f)
                {
                    const float e = std::min(bodyA.restitution, bodyB.restitution);
                    const float impulseMag = -(1.0f + e) * velAlongNormal / invMassSum;
                    const Vec3 impulse = normal * impulseMag;
                    if (dynA) bodyA.velocity -= impulse * invMassA;
                    if (dynB) bodyB.velocity += impulse * invMassB;

                    const float frictionFactor = std::clamp(
                        1.0f - (bodyA.friction + bodyB.friction) * 0.5f * fixedDt * 8.0f,
                        0.0f, 1.0f
                    );
                    if (std::fabs(normal.y) > 0.5f)
                    {
                        if (dynA) { bodyA.velocity.x *= frictionFactor; bodyA.velocity.z *= frictionFactor; }
                        if (dynB) { bodyB.velocity.x *= frictionFactor; bodyB.velocity.z *= frictionFactor; }
                    }
                }

                lastEvents.push_back(CollisionEvent{ objA->getId(), objB->getId(), false, normal, penetration });
            }
        }
    }

    bool PhysicsWorld::raycast(
        const World& world,
        const Ray& ray,
        RaycastHit& outHit,
        std::uint64_t ignoreObjectId,
        float maxDistance,
        std::uint32_t layerMask
    ) const
    {
        bool hitFound = false;
        float closestDist = maxDistance;

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible() || obj->getId() == ignoreObjectId) continue;
            if (!obj->getMesh() && !obj->getPhysics().enabled) continue;
            if (obj->getPhysics().enabled && (obj->getPhysics().layer & layerMask) == 0u) continue;

            float tHit = 0.0f;
            Vec3 hitNormal;
            bool ok = false;

            if (obj->getPhysics().enabled && obj->getPhysics().shape == ColliderShape::Sphere)
            {
                ok = intersectRaySphere(ray, world.getWorldPosition(*obj), worldSphereRadius(*obj), tHit, hitNormal);
            }
            else
            {
                ok = ray.intersectAABB(computeWorldAABB(world, *obj), tHit, &hitNormal);
            }

            if (ok && tHit >= 0.0f && tHit < closestDist)
            {
                closestDist = tHit;
                hitFound = true;
                outHit.objectId = obj->getId();
                outHit.distance = tHit;
                outHit.point = ray.pointAt(tHit);
                outHit.normal = hitNormal;
            }
        }
        return hitFound;
    }

    std::vector<std::uint64_t> PhysicsWorld::overlapSphere(
        const World& world,
        const Vec3& center,
        float radius,
        std::uint32_t layerMask
    ) const
    {
        std::vector<std::uint64_t> hits;
        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible() || !obj->getPhysics().enabled) continue;
            if ((obj->getPhysics().layer & layerMask) == 0u) continue;
            Vec3 n; float pen = 0.0f;
            if (testSphereVsAABB(center, radius, computeWorldAABB(world, *obj), n, pen))
            {
                hits.push_back(obj->getId());
            }
        }
        return hits;
    }

    void PhysicsWorld::setGravity(const Vec3& newGravity) noexcept { gravity = newGravity; }
    const Vec3& PhysicsWorld::getGravity() const noexcept { return gravity; }
    void PhysicsWorld::setFixedTimeStep(float dt) noexcept
    {
        if (std::isfinite(dt) && dt > 1e-4f && dt <= 0.1f) fixedTimeStep = dt;
    }
    float PhysicsWorld::getFixedTimeStep() const noexcept { return fixedTimeStep; }
    const std::vector<CollisionEvent>& PhysicsWorld::getLastEvents() const noexcept { return lastEvents; }

    bool PhysicsWorld::hadTriggerOverlap(std::uint64_t idA, std::uint64_t idB) const noexcept
    {
        for (const auto& ev : lastEvents)
        {
            if (!ev.isTrigger) continue;
            if ((ev.bodyA == idA && ev.bodyB == idB) || (ev.bodyA == idB && ev.bodyB == idA)) return true;
        }
        return false;
    }
}
