/**
 * @file Transform.hpp
 * @brief Local position, Euler rotation, and scale component.
 */
#pragma once

#include "horizon/Core/Math.hpp"

namespace horizon
{
    /// @brief Public class Transform declared in Transform.hpp.
    class Transform
    {
    public:
        Transform();

        Vec3 position;
        Vec3 rotation;
        Vec3 scale;

        [[nodiscard]] Mat4 toMatrix() const noexcept;
    };
}
