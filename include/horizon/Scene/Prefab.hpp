/**
 * @file Prefab.hpp
 * @brief Reusable .hprefab serialization and instantiation helpers.
 */
#pragma once

#include "horizon/Scene/World.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace horizon
{
    /// @brief Public class Prefab declared in Prefab.hpp.
    class Prefab
    {
    public:
        static bool saveObjectToFile(
            const World& world,
            std::uint64_t objectId,
            const std::filesystem::path& prefabPath,
            std::string* errorMessage = nullptr
        );

        static GameObject* spawnFromFile(
            World& world,
            const std::filesystem::path& prefabPath,
            const Vec3& position,
            std::string* errorMessage = nullptr
        );
    };
}
