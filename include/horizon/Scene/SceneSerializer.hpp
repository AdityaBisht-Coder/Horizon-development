/**
 * @file SceneSerializer.hpp
 * @brief HORIZON_SCENE v1/v2 text serializer and deserializer.
 */
#pragma once

#include "horizon/Scene/World.hpp"

#include <filesystem>
#include <string>

namespace horizon
{
    class AssetManager;

    /// @brief Public class SceneSerializer declared in SceneSerializer.hpp.
    class SceneSerializer
    {
    public:
        // Save a World to a Horizon scene file (atomic temp-file replace).
        // When projectRoot is provided, asset paths inside the project are stored
        // portably as forward-slash project-relative paths.
        static bool save(
            const World& world,
            const std::string& filepath,
            std::string* errorMessage = nullptr,
            const std::filesystem::path& projectRoot = {}
        );

        // Load a scene file into a World (HORIZON_SCENE 1 & 2 compatible).
        // If assets/projectRoot are provided, custom OBJ models resolve via
        // project-relative paths (with safe migration of legacy absolute paths
        // inside projectRoot) and missing assets are reported without crashing.
        static bool load(
            const std::string& filepath,
            World& world,
            std::string* errorMessage = nullptr,
            const std::filesystem::path& projectRoot = {},
            AssetManager* assets = nullptr
        );
    };
}
