/**
 * @file PhysicsWorld.hpp
 * @brief Built-in spatial-hash broadphase, AABB/Sphere/Capsule narrowphase, raycasts, and PhysicsStats.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Scene/World.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace horizon
{
    /// @brief Public struct CollisionEvent declared in PhysicsWorld.hpp.
    struct CollisionEvent
    {
        std::uint64_t bodyA = 0;
        std::uint64_t bodyB = 0;
        bool isTrigger = false;
        Vec3 normal = Vec3(0.0f, 1.0f, 0.0f);
        float penetration = 0.0f;
    };

    /// @brief Public struct RaycastHit declared in PhysicsWorld.hpp.
    struct RaycastHit
    {
        std::uint64_t objectId = 0;
        float distance = 0.0f;
        Vec3 point;
        Vec3 normal;
    };

    /// @brief Public struct PhysicsStats declared in PhysicsWorld.hpp.
    struct PhysicsStats
    {
        std::size_t totalBodies = 0;
        std::size_t broadphaseCandidatePairs = 0;
        std::size_t narrowphaseTests = 0;
        std::size_t collisionsDetected = 0;
        std::size_t allPairsBaseline = 0;
        double stepTimeMs = 0.0;
    };

    /// @brief Public class PhysicsWorld declared in PhysicsWorld.hpp.
    class PhysicsWorld
    {
    public:
        PhysicsWorld() = default;

        void step(World& world, float deltaTime);
        void fixedUpdate(World& world, float fixedDt);
        void resetAccumulator() noexcept;

        AABB computeWorldAABB(const World& world, const GameObject& object) const;

        bool raycast(
            const World& world,
            const Ray& ray,
            RaycastHit& outHit,
            std::uint64_t ignoreObjectId = 0,
            float maxDistance = 500.0f,
            std::uint32_t layerMask = 0xFFFFFFFFu
        ) const;

        // Exact Möller-Trumbore raycast against visible mesh triangles (ignoring ignoreObjectId and its descendants).
        // Ideal for vehicle suspension rays hitting real roads, ramps, and uneven terrain.
        bool raycastMeshes(
            const World& world,
            const Ray& ray,
            RaycastHit& outHit,
            std::uint64_t ignoreObjectId = 0,
            float maxDistance = 500.0f,
            std::uint32_t layerMask = 0xFFFFFFFFu
        ) const;

        std::vector<std::uint64_t> overlapSphere(
            const World& world,
            const Vec3& center,
            float radius,
            std::uint32_t layerMask = 0xFFFFFFFFu
        ) const;

        void setGravity(const Vec3& newGravity) noexcept;
        const Vec3& getGravity() const noexcept;

        void setFixedTimeStep(float dt) noexcept;
        float getFixedTimeStep() const noexcept;

        void setBroadphaseCellSize(float cellSize) noexcept;
        float getBroadphaseCellSize() const noexcept;

        void setProfilingEnabled(bool enabled) noexcept;
        bool isProfilingEnabled() const noexcept;
        const PhysicsStats& getLastStats() const noexcept;

        const std::vector<CollisionEvent>& getLastEvents() const noexcept;
        bool hadTriggerOverlap(std::uint64_t idA, std::uint64_t idB) const noexcept;

    private:
        Vec3 gravity = Vec3(0.0f, -14.0f, 0.0f);
        float fixedTimeStep = 1.0f / 60.0f;
        float broadphaseCellSize = 4.0f;
        float accumulator = 0.0f;
        int maxSubSteps = 4;
        bool profilingEnabled = true;
        PhysicsStats lastStats{};

        std::vector<CollisionEvent> lastEvents;
    };
}
