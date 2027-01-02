/**
 * @file SceneryKinds.hpp
 * @brief Procedural scenery category enumeration.
 */
#pragma once
// Phase 9 scenery tags.
//
// ChunkData only has four instance lists (pine, bush, rock, grass). Rather than change that
// struct, extra scenery travels in the bush and rock lists and is identified by its tint:
// tint.x = kind * kStride + shade. Kind 0 means "a plain bush or rock", so untagged data is
// unchanged. ProceduralWorldManager decodes this before anything reaches the renderer.

#include "horizon/Core/Math.hpp"

#include <algorithm>

namespace horizon::worldgen::scenery
{
    /// @brief Public enumeration Kind declared in SceneryKinds.hpp.
    enum class Kind : int
    {
        Natural = 0,
        Broadleaf,      // bush list
        DeadTree,       // everything below travels in the rock list
        Log,
        Cactus,
        Cabin,
        House,
        Barn,
        Ruin,
        Shelter,
        Fence,
        Pole,
        Wire,
        Delineator,
        Guardrail,
        WarningSign,
        DirectionBoard,
        Milestone,
        Bench,
        ViewRail,
        Lamp,
        Culvert,
        Count
    };

    inline constexpr float kStride = 16.0f;

    inline Vec3 encodeTint(Kind kind, float shade, float g = 1.0f, float b = 1.0f) noexcept
    {
        return Vec3(static_cast<float>(kind) * kStride + std::clamp(shade, 0.0f, kStride - 1.0f), g, b);
    }

    inline Kind kindOf(const Vec3& tint) noexcept
    {
        const int k = static_cast<int>(tint.x / kStride);
        return (k > 0 && k < static_cast<int>(Kind::Count)) ? static_cast<Kind>(k) : Kind::Natural;
    }

    inline float shadeOf(const Vec3& tint) noexcept
    {
        return tint.x - static_cast<float>(static_cast<int>(kindOf(tint))) * kStride;
    }
}
