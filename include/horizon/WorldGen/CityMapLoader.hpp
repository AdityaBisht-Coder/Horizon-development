/**
 * @file CityMapLoader.hpp
 * @brief Static city mesh and collision loader with clean unload parity.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/WorldGen/MapRegistry.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    class AssetManager;
    class ScriptEngine;
    class World;

    namespace worldgen
    {
        struct CityMapStats
        {
            std::string mapId;
            std::string assetPath;
            double loadMs = 0.0;
            double lastUnloadMs = 0.0;
            std::size_t meshCount = 0;
            std::size_t materialCount = 0;
            std::size_t textureCount = 0;
            std::size_t vertexCount = 0;
            std::size_t triangleCount = 0;
            std::size_t roadCollisionTris = 0;
            std::size_t solidCollisionTris = 0;
            std::size_t joltBodyCount = 0;
            AABB worldBounds{};
        };

        // Modular loader for static city / handcrafted environment GLB maps.
        // Tracks every created GameObject, registered texture key, and Jolt static body
        // so map switching cleanly unloads 100% of resources with zero leaks or duplicates.
        class CityMapLoader
        {
        public:
            CityMapLoader() = default;
            ~CityMapLoader() = default;

            CityMapLoader(const CityMapLoader&) = delete;
            CityMapLoader& operator=(const CityMapLoader&) = delete;

            bool load(
                const MapDefinition& def,
                AssetManager& assets,
                World& world,
                ScriptEngine* scripts,
                std::string* outError = nullptr
            );

            void unload(
                AssetManager& assets,
                World& world,
                ScriptEngine* scripts
            );

            [[nodiscard]] bool isLoaded() const noexcept { return loaded; }
            [[nodiscard]] const CityMapStats& getStats() const noexcept { return stats; }
            [[nodiscard]] const std::string& getActiveMapId() const noexcept { return stats.mapId; }

            // Fast O(1) approximate road/ground elevation query for Free/Chase cameras.
            [[nodiscard]] float sampleGroundHeight(float wx, float wz) const noexcept;

        private:
            bool loaded = false;
            std::uint64_t rootObjectId = 0;
            std::vector<std::uint64_t> createdObjectIds;
            std::vector<std::string> registeredTextureKeys;
            std::vector<std::uint32_t> joltBodyIds;
            float fallbackGroundY = 0.0f;

            // Lightweight 64x64 ground-height spatial lookup built from horizontal drivable triangles.
            static constexpr int kGroundGridRes = 64;
            AABB groundGridBounds{};
            bool hasGroundGrid = false;
            std::vector<float> groundHeightGrid;
            CityMapStats stats{};
        };
    }
}
