#include "horizon/Scene/Transform.hpp"

namespace horizon
{
    Transform::Transform()
        : position(0.0f, 0.0f, 0.0f),
          rotation(0.0f, 0.0f, 0.0f),
          scale(1.0f, 1.0f, 1.0f)
    {
    }

    Mat4 Transform::toMatrix() const noexcept
    {
        return Mat4::fromTRS(position, rotation, scale);
    }
}
