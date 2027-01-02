/**
 * @file Light.hpp
 * @brief Directional and point light component definitions.
 */
#pragma once

#include "horizon/Core/Math.hpp"

namespace horizon
{
    /// @brief Public enumeration LightType declared in Light.hpp.
    enum class LightType
    {
        Directional,
        Point,
        Spot
    };

    /// @brief Public struct Light declared in Light.hpp.
    struct Light
    {
        bool enabled = false;
        LightType type = LightType::Point;
        Vec3 color = Vec3(1.0f, 0.96f, 0.9f);
        float intensity = 1.0f;
        float range = 14.0f;
        Vec3 direction = Vec3(-0.4f, -1.0f, -0.3f);
        float spotInnerAngleDeg = 18.0f;
        float spotOuterAngleDeg = 32.0f;
    };
}
