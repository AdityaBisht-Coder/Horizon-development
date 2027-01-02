/**
 * @file PhysicsBackend.hpp
 * @brief Physics backend enum (Horizon vs Jolt) and surface material classification.
 */
#pragma once

#include <cstdint>
#include <string_view>

namespace horizon
{
    // Selectable physics backends. Horizon v0.39.0 remains the safe default.
    // Experimental Jolt Physics v5.7.0 is isolated behind HORIZON_ENABLE_JOLT.
    /// @brief Public enumeration PhysicsBackendType declared in PhysicsBackend.hpp.
    enum class PhysicsBackendType : std::int32_t
    {
        Horizon = 0,
        Jolt = 1
    };

    /// @brief Public enumeration SurfaceMaterialType declared in PhysicsBackend.hpp.
    enum class SurfaceMaterialType : std::int32_t
    {
        DryAsphalt = 0,
        WetAsphalt = 1,
        Gravel = 2,
        Grass = 3,
        Dirt = 4
    };

    [[nodiscard]] inline constexpr const char* physicsBackendToString(PhysicsBackendType backend) noexcept
    {
        switch (backend)
        {
        case PhysicsBackendType::Horizon: return "Horizon";
        case PhysicsBackendType::Jolt: return "Jolt (Experimental)";
        }
        return "Unknown";
    }

    [[nodiscard]] inline constexpr const char* surfaceMaterialToString(SurfaceMaterialType mat) noexcept
    {
        switch (mat)
        {
        case SurfaceMaterialType::DryAsphalt: return "Dry Asphalt";
        case SurfaceMaterialType::WetAsphalt: return "Wet Asphalt";
        case SurfaceMaterialType::Gravel: return "Gravel";
        case SurfaceMaterialType::Grass: return "Grass";
        case SurfaceMaterialType::Dirt: return "Dirt";
        }
        return "Dry Asphalt";
    }

    [[nodiscard]] inline constexpr float surfaceMaterialFriction(SurfaceMaterialType mat) noexcept
    {
        switch (mat)
        {
        case SurfaceMaterialType::DryAsphalt: return 1.05f;
        case SurfaceMaterialType::WetAsphalt: return 0.68f;
        case SurfaceMaterialType::Gravel: return 0.58f;
        case SurfaceMaterialType::Grass: return 0.45f;
        case SurfaceMaterialType::Dirt: return 0.52f;
        }
        return 1.0f;
    }

    // Reusable case-insensitive surface classifier from object/material names.
    // Returns true if the name represents a drivable surface (road or terrain).
    [[nodiscard]] inline bool classifySurfaceFromName(std::string_view name, SurfaceMaterialType& outSurface) noexcept
    {
        auto containsCI = [](std::string_view hay, std::string_view needle) noexcept -> bool {
            if (needle.empty() || hay.size() < needle.size()) return false;
            for (std::size_t i = 0; i + needle.size() <= hay.size(); ++i)
            {
                bool match = true;
                for (std::size_t j = 0; j < needle.size(); ++j)
                {
                    char a = hay[i + j];
                    char b = needle[j];
                    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
                    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + ('a' - 'A'));
                    if (a != b) { match = false; break; }
                }
                if (match) return true;
            }
            return false;
        };

        if (containsCI(name, "wet") && (containsCI(name, "asphalt") || containsCI(name, "road") || containsCI(name, "track")))
        {
            outSurface = SurfaceMaterialType::WetAsphalt;
            return true;
        }
        if (containsCI(name, "gravel"))
        {
            outSurface = SurfaceMaterialType::Gravel;
            return true;
        }
        if (containsCI(name, "grass") || containsCI(name, "meadow") || containsCI(name, "lawn"))
        {
            outSurface = SurfaceMaterialType::Grass;
            return true;
        }
        if (containsCI(name, "road") || containsCI(name, "asphalt") || containsCI(name, "track") ||
            containsCI(name, "bridge") || containsCI(name, "floor") || containsCI(name, "ramp") ||
            containsCI(name, "platform"))
        {
            outSurface = SurfaceMaterialType::DryAsphalt;
            return true;
        }
        if (containsCI(name, "terrain") || containsCI(name, "ground") || containsCI(name, "slope") ||
            containsCI(name, "dirt") || containsCI(name, "soil") || containsCI(name, "mud"))
        {
            outSurface = SurfaceMaterialType::Dirt;
            return true;
        }
        return false;
    }

    [[nodiscard]] inline constexpr bool isJoltBackendCompiled() noexcept
    {
#ifdef HORIZON_ENABLE_JOLT
        return true;
#else
        return false;
#endif
    }
}
