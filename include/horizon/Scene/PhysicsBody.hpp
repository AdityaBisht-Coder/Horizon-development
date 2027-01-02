/**
 * @file PhysicsBody.hpp
 * @brief Entity physics body type and collider shape component.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <cstdint>

namespace horizon
{
    /// @brief Public enumeration BodyType declared in PhysicsBody.hpp.
    enum class BodyType
    {
        Static,
        Dynamic,
        Kinematic
    };

    /// @brief Public enumeration ColliderShape declared in PhysicsBody.hpp.
    enum class ColliderShape
    {
        Box,
        Sphere,
        Capsule
    };

    /// @brief Public struct PhysicsBody declared in PhysicsBody.hpp.
    struct PhysicsBody
    {
        bool enabled = false;
        BodyType type = BodyType::Static;
        ColliderShape shape = ColliderShape::Box;

        float mass = 1.0f;
        float gravityScale = 1.0f;
        float restitution = 0.2f;
        float friction = 0.5f;

        Vec3 velocity = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 halfExtents = Vec3(0.5f, 0.5f, 0.5f);

        // Sphere & Capsule collider dimensions (local units, scaled by Transform).
        float radius = 0.5f;
        float height = 1.5f;

        // Collision layers & bitmask filtering (v0.28+).
        std::uint32_t layer = 1u;
        std::uint32_t mask = 0xFFFFFFFFu;

        // Character controller flags (v0.28+).
        bool isCharacterController = false;
        float stepOffset = 0.35f;
        float slopeLimit = 45.0f;

        bool autoBounds = true;
        bool isGrounded = false;
        bool isTrigger = false;
    };
}
