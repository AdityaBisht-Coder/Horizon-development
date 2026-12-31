#include "horizon/Physics/PhysicsWorld.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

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
                outNormal = diff / dist;
                outPen = rS - dist;
            }
            else
            {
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

            if (oy <= ox && oy <= oz) { outNormal = Vec3(0.0f, diff.y >= 0.0f ? 1.0f : -1.0f, 0.0f); outPen = oy; }
            else if (ox <= oz) { outNormal = Vec3(diff.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f); outPen = ox; }
            else { outNormal = Vec3(0.0f, 0.0f, diff.z >= 0.0f ? 1.0f : -1.0f); outPen = oz; }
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

        // Exact ray vs finite vertical capsule (cylinder shaft + 2 hemispherical endcaps).
        bool intersectRayCapsule(
            const Ray& ray, const Vec3& a, const Vec3& b, float radius,
            float& outT, Vec3& outNormal
        )
        {
            bool found = false;
            float bestT = 1e30f;
            Vec3 bestN(0.0f, 1.0f, 0.0f);

            // Endcap spheres.
            float tCap = 0.0f;
            Vec3 nCap;
            if (intersectRaySphere(ray, a, radius, tCap, nCap) && tCap < bestT)
            {
                bestT = tCap; bestN = nCap; found = true;
            }
            if (intersectRaySphere(ray, b, radius, tCap, nCap) && tCap < bestT)
            {
                bestT = tCap; bestN = nCap; found = true;
            }

            // Infinite cylinder around Y axis clipped to [a.y, b.y].
            const float dx = ray.direction.x;
            const float dz = ray.direction.z;
            const float ox = ray.origin.x - a.x;
            const float oz = ray.origin.z - a.z;
            const float A = dx * dx + dz * dz;
            if (A > 1e-6f)
            {
                const float B = 2.0f * (ox * dx + oz * dz);
                const float C = ox * ox + oz * oz - radius * radius;
                const float disc = B * B - 4.0f * A * C;
                if (disc >= 0.0f)
                {
                    const float sq = std::sqrt(disc);
                    const float roots[2] = { (-B - sq) / (2.0f * A), (-B + sq) / (2.0f * A) };
                    const float minY = std::min(a.y, b.y);
                    const float maxY = std::max(a.y, b.y);
                    for (float t : roots)
                    {
                        if (t < 0.0f || t >= bestT) continue;
                        const Vec3 p = ray.pointAt(t);
                        if (p.y >= minY && p.y <= maxY)
                        {
                            bestT = t;
                            bestN = Vec3(p.x - a.x, 0.0f, p.z - a.z).normalized();
                            found = true;
                        }
                    }
                }
            }

            if (found)
            {
                outT = bestT;
                outNormal = bestN;
            }
            return found;
        }

        // Spatial grid cell hashing for broadphase.
        struct CellKey
        {
            std::int32_t x, y, z;
            bool operator==(const CellKey& o) const noexcept { return x == o.x && y == o.y && z == o.z; }
        };

        struct CellKeyHash
        {
            std::size_t operator()(const CellKey& k) const noexcept
            {
                std::size_t h = static_cast<std::size_t>(k.x) * 73856093u;
                h ^= static_cast<std::size_t>(k.y) * 19349663u;
                h ^= static_cast<std::size_t>(k.z) * 83492791u;
                return h;
            }
        };

        std::uint64_t packPairKey(std::size_t i, std::size_t j) noexcept
        {
            const std::uint64_t lo = static_cast<std::uint64_t>(std::min(i, j));
            const std::uint64_t hi = static_cast<std::uint64_t>(std::max(i, j));
            return (hi << 32) | lo;
        }
    }

    void PhysicsWorld::resetAccumulator() noexcept
    {
        accumulator = 0.0f;
        lastEvents.clear();
        lastStats = PhysicsStats{};
    }

    AABB PhysicsWorld::computeWorldAABB(const World& world, const GameObject& object) const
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
            Vec3 a, b; float r = 0.5f;
            capsuleEndpoints(world, object, a, b, r);
            return AABB(Vec3(worldPos.x - r, a.y - r, worldPos.z - r),
                        Vec3(worldPos.x + r, b.y + r, worldPos.z + r));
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

        const auto startTime = profilingEnabled
            ? std::chrono::steady_clock::now()
            : std::chrono::steady_clock::time_point{};

        std::vector<GameObject*> bodies;
        bodies.reserve(world.getObjectCount());
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->isVisible() && obj->getPhysics().enabled)
            {
                bodies.push_back(obj.get());
            }
        }

        const std::size_t n = bodies.size();
        lastStats = PhysicsStats{};
        lastStats.totalBodies = n;
        lastStats.allPairsBaseline = (n > 1) ? (n * (n - 1)) / 2 : 0;

        // 1. Integrate dynamic bodies.
        for (GameObject* obj : bodies)
        {
            PhysicsBody& body = obj->getPhysics();
            body.isGrounded = false;
            if (body.type != BodyType::Dynamic || body.isTrigger) continue;

            body.velocity += gravity * (body.gravityScale * fixedDt);
            obj->getTransform().position += body.velocity * fixedDt;
        }

        // 2. Cache world AABBs & build uniform spatial-hash grid broadphase.
        std::vector<AABB> worldBoxes(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            worldBoxes[i] = computeWorldAABB(world, *bodies[i]);
        }

        std::unordered_map<CellKey, std::vector<std::size_t>, CellKeyHash> grid;
        std::vector<std::size_t> largeBodies; // Fallback list for huge objects spanning many cells.
        const float invCell = 1.0f / std::max(0.5f, broadphaseCellSize);
        constexpr int kMaxCellsPerBody = 64;

        for (std::size_t i = 0; i < n; ++i)
        {
            const AABB& b = worldBoxes[i];
            const std::int32_t minX = static_cast<std::int32_t>(std::floor(b.min.x * invCell));
            const std::int32_t minY = static_cast<std::int32_t>(std::floor(b.min.y * invCell));
            const std::int32_t minZ = static_cast<std::int32_t>(std::floor(b.min.z * invCell));
            const std::int32_t maxX = static_cast<std::int32_t>(std::floor(b.max.x * invCell));
            const std::int32_t maxY = static_cast<std::int32_t>(std::floor(b.max.y * invCell));
            const std::int32_t maxZ = static_cast<std::int32_t>(std::floor(b.max.z * invCell));

            const std::int64_t span =
                static_cast<std::int64_t>(maxX - minX + 1) *
                static_cast<std::int64_t>(maxY - minY + 1) *
                static_cast<std::int64_t>(maxZ - minZ + 1);

            if (span <= 0 || span > kMaxCellsPerBody)
            {
                largeBodies.push_back(i);
                continue;
            }

            for (std::int32_t x = minX; x <= maxX; ++x)
                for (std::int32_t y = minY; y <= maxY; ++y)
                    for (std::int32_t z = minZ; z <= maxZ; ++z)
                        grid[CellKey{ x, y, z }].push_back(i);
        }

        std::unordered_set<std::uint64_t> seenPairs;
        std::vector<std::pair<std::size_t, std::size_t>> candidates;
        candidates.reserve(n * 2);

        auto tryAddPair = [&](std::size_t i, std::size_t j) {
            if (i == j) return;
            const std::uint64_t key = packPairKey(i, j);
            if (seenPairs.insert(key).second)
            {
                candidates.emplace_back(std::min(i, j), std::max(i, j));
            }
        };

        for (const auto& [_, bucket] : grid)
        {
            for (std::size_t a = 0; a < bucket.size(); ++a)
                for (std::size_t b = a + 1; b < bucket.size(); ++b)
                    tryAddPair(bucket[a], bucket[b]);
        }

        for (std::size_t li : largeBodies)
        {
            for (std::size_t j = 0; j < n; ++j)
            {
                if (li != j) tryAddPair(li, j);
            }
        }

        lastStats.broadphaseCandidatePairs = candidates.size();

        // 3. Narrowphase shape-specific detection & impulse response.
        for (const auto& [i, j] : candidates)
        {
            GameObject* objA = bodies[i];
            GameObject* objB = bodies[j];
            PhysicsBody& bodyA = objA->getPhysics();
            PhysicsBody& bodyB = objB->getPhysics();

            if ((bodyA.layer & bodyB.mask) == 0u || (bodyB.layer & bodyA.mask) == 0u) continue;
            const bool dynA = (bodyA.type == BodyType::Dynamic && !bodyA.isTrigger);
            const bool dynB = (bodyB.type == BodyType::Dynamic && !bodyB.isTrigger);
            if (!dynA && !dynB && !bodyA.isTrigger && !bodyB.isTrigger) continue;

            // Fast AABB rejection before shape-specific narrowphase.
            if (!worldBoxes[i].intersects(worldBoxes[j])) continue;
            ++lastStats.narrowphaseTests;

            bool hit = false;
            Vec3 normal(0.0f, 1.0f, 0.0f);
            float penetration = 0.0f;
            const ColliderShape sA = bodyA.shape;
            const ColliderShape sB = bodyB.shape;

            if (sA == ColliderShape::Box && sB == ColliderShape::Box)
            {
                hit = testBoxVsBox(worldBoxes[i], worldBoxes[j], normal, penetration);
            }
            else if (sA == ColliderShape::Sphere && sB == ColliderShape::Sphere)
            {
                hit = testSphereVsSphere(world.getWorldPosition(*objA), worldSphereRadius(*objA),
                                         world.getWorldPosition(*objB), worldSphereRadius(*objB),
                                         normal, penetration);
            }
            else if (sA == ColliderShape::Sphere && sB == ColliderShape::Box)
            {
                hit = testSphereVsAABB(world.getWorldPosition(*objA), worldSphereRadius(*objA),
                                       worldBoxes[j], normal, penetration);
            }
            else if (sA == ColliderShape::Box && sB == ColliderShape::Sphere)
            {
                hit = testSphereVsAABB(world.getWorldPosition(*objB), worldSphereRadius(*objB),
                                       worldBoxes[i], normal, penetration);
                normal = -normal;
            }
            else if (sA == ColliderShape::Capsule && sB == ColliderShape::Box)
            {
                Vec3 a0, a1; float rA = 0.5f;
                capsuleEndpoints(world, *objA, a0, a1, rA);
                const Vec3 pBox = closestPointOnAABB((a0 + a1) * 0.5f, worldBoxes[j]);
                const Vec3 pSeg = closestPointOnSegment(pBox, a0, a1);
                hit = testSphereVsAABB(pSeg, rA, worldBoxes[j], normal, penetration);
            }
            else if (sA == ColliderShape::Box && sB == ColliderShape::Capsule)
            {
                Vec3 b0, b1; float rB = 0.5f;
                capsuleEndpoints(world, *objB, b0, b1, rB);
                const Vec3 pBox = closestPointOnAABB((b0 + b1) * 0.5f, worldBoxes[i]);
                const Vec3 pSeg = closestPointOnSegment(pBox, b0, b1);
                hit = testSphereVsAABB(pSeg, rB, worldBoxes[i], normal, penetration);
                normal = -normal;
            }
            else if (sA == ColliderShape::Capsule && sB == ColliderShape::Sphere)
            {
                Vec3 a0, a1; float rA = 0.5f;
                capsuleEndpoints(world, *objA, a0, a1, rA);
                const Vec3 sc = world.getWorldPosition(*objB);
                hit = testSphereVsSphere(closestPointOnSegment(sc, a0, a1), rA, sc, worldSphereRadius(*objB), normal, penetration);
            }
            else if (sA == ColliderShape::Sphere && sB == ColliderShape::Capsule)
            {
                Vec3 b0, b1; float rB = 0.5f;
                capsuleEndpoints(world, *objB, b0, b1, rB);
                const Vec3 sc = world.getWorldPosition(*objA);
                hit = testSphereVsSphere(sc, worldSphereRadius(*objA), closestPointOnSegment(sc, b0, b1), rB, normal, penetration);
            }
            else // Capsule vs Capsule
            {
                Vec3 a0, a1, b0, b1; float rA = 0.5f, rB = 0.5f;
                capsuleEndpoints(world, *objA, a0, a1, rA);
                capsuleEndpoints(world, *objB, b0, b1, rB);
                Vec3 pA = (a0 + a1) * 0.5f;
                Vec3 pB = closestPointOnSegment(pA, b0, b1);
                pA = closestPointOnSegment(pB, a0, a1);
                hit = testSphereVsSphere(pA, rA, pB, rB, normal, penetration);
            }

            if (!hit) continue;
            ++lastStats.collisionsDetected;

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
                    1.0f - (bodyA.friction + bodyB.friction) * 0.5f * fixedDt * 8.0f, 0.0f, 1.0f);
                if (std::fabs(normal.y) > 0.5f)
                {
                    if (dynA) { bodyA.velocity.x *= frictionFactor; bodyA.velocity.z *= frictionFactor; }
                    if (dynB) { bodyB.velocity.x *= frictionFactor; bodyB.velocity.z *= frictionFactor; }
                }
            }

            lastEvents.push_back(CollisionEvent{ objA->getId(), objB->getId(), false, normal, penetration });
        }

        if (profilingEnabled)
        {
            lastStats.stepTimeMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - startTime
            ).count();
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
            else if (obj->getPhysics().enabled && obj->getPhysics().shape == ColliderShape::Capsule)
            {
                Vec3 a, b; float r = 0.5f;
                capsuleEndpoints(world, *obj, a, b, r);
                ok = intersectRayCapsule(ray, a, b, r, tHit, hitNormal);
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

    namespace
    {
        bool rayTriangleMT(
            const Ray& ray,
            const Vec3& v0,
            const Vec3& v1,
            const Vec3& v2,
            float& outT,
            Vec3& outNormal
        ) noexcept
        {
            const Vec3 e1 = v1 - v0;
            const Vec3 e2 = v2 - v0;
            const Vec3 h = ray.direction.cross(e2);
            const float a = e1.dot(h);
            if (std::fabs(a) < 1e-7f) return false;
            const float f = 1.0f / a;
            const Vec3 s = ray.origin - v0;
            const float u = f * s.dot(h);
            if (u < -1e-5f || u > 1.00001f) return false;
            const Vec3 q = s.cross(e1);
            const float v = f * ray.direction.dot(q);
            if (v < -1e-5f || u + v > 1.00001f) return false;
            const float t = f * e2.dot(q);
            if (t < 0.0f) return false;
            outT = t;
            Vec3 n = e1.cross(e2).normalized();
            if (n.dot(ray.direction) > 0.0f) n = -n;
            outNormal = n;
            return true;
        }
    }

    bool PhysicsWorld::raycastMeshes(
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
        const Ray normRay(ray.origin, ray.direction.normalized());

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible()) continue;
            if (ignoreObjectId != 0 && (obj->getId() == ignoreObjectId || world.isDescendantOf(obj->getId(), ignoreObjectId)))
                continue;
            const auto mesh = obj->getMesh();
            if (!mesh || mesh->getVertexCount() < 3) continue;
            if (obj->getPhysics().enabled && (obj->getPhysics().layer & layerMask) == 0u) continue;

            const Mat4 model = world.getWorldModelMatrix(*obj);
            const AABB localBox = mesh->getLocalBounds();
            if (localBox.isValid())
            {
                const Vec3 lc = localBox.center();
                const Vec3 lh = localBox.halfExtents();
                const Vec3 wc = model.transformPoint(lc);
                const float ex = std::fabs(model.m[0]) * lh.x + std::fabs(model.m[4]) * lh.y + std::fabs(model.m[8]) * lh.z;
                const float ey = std::fabs(model.m[1]) * lh.x + std::fabs(model.m[5]) * lh.y + std::fabs(model.m[9]) * lh.z;
                const float ez = std::fabs(model.m[2]) * lh.x + std::fabs(model.m[6]) * lh.y + std::fabs(model.m[10]) * lh.z;
                const AABB worldBox = AABB::fromCenterHalfExtents(wc, Vec3(ex, ey, ez));
                float boxT = 0.0f;
                if (!normRay.intersectAABB(worldBox, boxT) || boxT > closestDist) continue;
            }

            const auto& vd = mesh->getVertexData();
            for (std::size_t i = 0; i + 2 < vd.size(); i += 3)
            {
                const Vec3 p0 = model.transformPoint(Vec3(vd[i].px, vd[i].py, vd[i].pz));
                const Vec3 p1 = model.transformPoint(Vec3(vd[i + 1].px, vd[i + 1].py, vd[i + 1].pz));
                const Vec3 p2 = model.transformPoint(Vec3(vd[i + 2].px, vd[i + 2].py, vd[i + 2].pz));
                float t = 0.0f;
                Vec3 n;
                if (rayTriangleMT(normRay, p0, p1, p2, t, n) && t < closestDist)
                {
                    closestDist = t;
                    hitFound = true;
                    outHit.objectId = obj->getId();
                    outHit.distance = t;
                    outHit.point = normRay.pointAt(t);
                    outHit.normal = n;
                }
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
            bool overlap = false;
            const ColliderShape shape = obj->getPhysics().shape;

            if (shape == ColliderShape::Sphere)
            {
                overlap = testSphereVsSphere(center, radius, world.getWorldPosition(*obj), worldSphereRadius(*obj), n, pen);
            }
            else if (shape == ColliderShape::Capsule)
            {
                Vec3 a, b; float r = 0.5f;
                capsuleEndpoints(world, *obj, a, b, r);
                overlap = testSphereVsSphere(center, radius, closestPointOnSegment(center, a, b), r, n, pen);
            }
            else
            {
                overlap = testSphereVsAABB(center, radius, computeWorldAABB(world, *obj), n, pen);
            }

            if (overlap) hits.push_back(obj->getId());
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
    void PhysicsWorld::setBroadphaseCellSize(float cellSize) noexcept
    {
        if (std::isfinite(cellSize) && cellSize >= 0.5f && cellSize <= 64.0f) broadphaseCellSize = cellSize;
    }
    float PhysicsWorld::getBroadphaseCellSize() const noexcept { return broadphaseCellSize; }
    void PhysicsWorld::setProfilingEnabled(bool enabled) noexcept { profilingEnabled = enabled; }
    bool PhysicsWorld::isProfilingEnabled() const noexcept { return profilingEnabled; }
    const PhysicsStats& PhysicsWorld::getLastStats() const noexcept { return lastStats; }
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
