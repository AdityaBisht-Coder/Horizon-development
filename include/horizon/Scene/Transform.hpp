#pragma once

#include "horizon/Core/Math.hpp"

namespace horizon
{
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
