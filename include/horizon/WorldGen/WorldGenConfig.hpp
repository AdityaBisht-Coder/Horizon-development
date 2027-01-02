/**
 * @file WorldGenConfig.hpp
 * @brief Deterministic world seeding, biome/road enums, ChunkCoord, and atmosphere configs.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace horizon::worldgen
{
    /// @brief Public enumeration BiomeType declared in WorldGenConfig.hpp.
    enum class BiomeType : std::uint8_t
    {
        Mountain = 0,
        Valley = 1,
        Desert = 2,
        Forest = 3,
        Snow = 4,
        Coast = 5,
        Count = 6
    };

    inline constexpr std::size_t kBiomeCount = static_cast<std::size_t>(BiomeType::Count);

    inline const char* biomeTypeToString(BiomeType b) noexcept
    {
        switch (b)
        {
        case BiomeType::Mountain: return "Mountain";
        case BiomeType::Valley:   return "Valley";
        case BiomeType::Desert:   return "Desert";
        case BiomeType::Forest:   return "Forest";
        case BiomeType::Snow:     return "Snow";
        case BiomeType::Coast:    return "Coast";
        default:                  return "Unknown";
        }
    }

    inline SurfaceMaterialType biomeSurfaceMaterial(BiomeType b) noexcept
    {
        switch (b)
        {
        case BiomeType::Mountain: return SurfaceMaterialType::Gravel;
        case BiomeType::Valley:   return SurfaceMaterialType::Grass;
#ifdef HORIZON_EXTENDED_SURFACES
        case BiomeType::Desert:   return SurfaceMaterialType::Sand;
        case BiomeType::Snow:     return SurfaceMaterialType::Snow;
        case BiomeType::Coast:    return SurfaceMaterialType::Sand;
#else
        case BiomeType::Desert:   return SurfaceMaterialType::Dirt;
        case BiomeType::Snow:     return SurfaceMaterialType::Gravel;
        case BiomeType::Coast:    return SurfaceMaterialType::Dirt;
#endif
        case BiomeType::Forest:   return SurfaceMaterialType::Dirt;
        default:                  return SurfaceMaterialType::Dirt;
        }
    }

    /// @brief Public enumeration RoadType declared in WorldGenConfig.hpp.
    enum class RoadType : std::uint8_t
    {
        None = 0,
        Highway = 1,
        Mountain = 2,
        Valley = 3,
        Desert = 4,
        Forest = 5,
        Coast = 6
    };

    inline const char* roadTypeToString(RoadType r) noexcept
    {
        switch (r)
        {
        case RoadType::Highway:  return "Highway";
        case RoadType::Mountain: return "Mountain";
        case RoadType::Valley:   return "Valley";
        case RoadType::Desert:   return "Desert";
        case RoadType::Forest:   return "Forest";
        case RoadType::Coast:    return "Coast";
        default:                 return "None";
        }
    }

    // Phase 9: Biome-specific atmospheric profile for smooth per-frame atmosphere blending.
    /// @brief Public struct BiomeAtmosphere declared in WorldGenConfig.hpp.
    struct BiomeAtmosphere
    {
        Vec3 fogColor{ 0.72f, 0.75f, 0.80f };
        float fogDensity = 0.0018f;
        float fogHeightBase = 24.0f;
        float fogHeightFalloff = 0.008f;
        Vec3 sunTint{ 1.0f, 0.94f, 0.84f };
        float sunIntensity = 2.0f;
    };

    /// @brief Public struct ChunkCoord declared in WorldGenConfig.hpp.
    struct ChunkCoord
    {
        int x = 0;
        int z = 0;
        bool operator==(const ChunkCoord& o) const noexcept { return x == o.x && z == o.z; }
        bool operator!=(const ChunkCoord& o) const noexcept { return !(*this == o); }
    };

    /// @brief Public struct ChunkCoordHash declared in WorldGenConfig.hpp.
    struct ChunkCoordHash
    {
        std::size_t operator()(const ChunkCoord& c) const noexcept
        {
            const std::uint64_t ux = static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.x));
            const std::uint64_t uz = static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.z));
            std::uint64_t h = (ux * 0x9E3779B97F4A7C15ULL) ^ (uz * 0xBF58476D1CE4E5B9ULL);
            h ^= h >> 30;
            h *= 0xBF58476D1CE4E5B9ULL;
            h ^= h >> 27;
            h *= 0x94D049BB133111EBULL;
            h ^= h >> 31;
            return static_cast<std::size_t>(h);
        }
    };

    // Deterministic splitmix64 coordinate/subsystem mixer (zero global RNG state).
    inline std::uint64_t hashMix64(std::uint64_t x) noexcept
    {
        x += 0x9E3779B97F4A7C15ULL;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
        return x ^ (x >> 31);
    }

    inline std::uint64_t deriveSubSeed(std::uint64_t worldSeed, int cx, int cz, std::uint64_t subsystemTag, std::uint64_t categoryTag = 0) noexcept
    {
        std::uint64_t h = hashMix64(worldSeed ^ subsystemTag);
        h = hashMix64(h ^ static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)));
        h = hashMix64(h ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cz)) << 1));
        h = hashMix64(h ^ categoryTag);
        return h;
    }

    // Phase 9: World-space spatial cell hash (chunk-boundary-invariant placement).
    inline std::uint64_t deriveWorldCellSeed(std::uint64_t worldSeed, int cellX, int cellZ, std::uint64_t categoryTag) noexcept
    {
        std::uint64_t h = hashMix64(worldSeed ^ (categoryTag * 0x9E3779B97F4A7C15ULL));
        h = hashMix64(h ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cellX)) * 0xBF58476D1CE4E5B9ULL));
        h = hashMix64(h ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cellZ)) * 0x94D049BB133111EBULL));
        return h;
    }

    /// @brief Public struct DeterministicRng declared in WorldGenConfig.hpp.
    struct DeterministicRng
    {
        std::uint64_t state = 1;
        explicit DeterministicRng(std::uint64_t seed) noexcept : state(seed ? seed : 0xA5A5A5A5A5A5A5A5ULL) {}
        std::uint64_t nextU64() noexcept
        {
            state = hashMix64(state);
            return state;
        }
        float nextFloat01() noexcept
        {
            return static_cast<float>(nextU64() >> 40) * (1.0f / 16777216.0f);
        }
        float range(float lo, float hi) noexcept
        {
            return lo + (hi - lo) * nextFloat01();
        }
    };

    // Central world-generation configuration (zero magic constants scattered across modules).
    /// @brief Public struct WorldGenConfig declared in WorldGenConfig.hpp.
    struct WorldGenConfig
    {
        std::uint64_t seed = 19820601ULL;
        float chunkSize = 128.0f;           // Meters per chunk edge
        int terrainResLod0 = 40;            // Quads per edge for near chunks (40x40 -> 3,200 tris)
        int terrainResLod1 = 20;            // Quads per edge for mid chunks (20x20 -> 800 tris)
        int terrainResLod2 = 10;            // Quads per edge for far chunks (10x10 -> 200 tris)
        int collisionRes = 24;              // Lightweight Jolt static mesh quads per edge (24x24 -> 1,152 tris)
        int splatTextureSize = 128;         // Procedural per-chunk world-space RGBA8 biome albedo map

        int loadRadiusChunks = 3;           // 7x7 active window around player (896m x 896m)
        int unloadRadiusChunks = 4;         // Hysteresis threshold preventing boundary thrashing
        int syncSpawnRadiusChunks = 1;      // 3x3 guaranteed synchronous preload around spawn
        int maxUploadsPerFrame = 2;         // GPU/Jolt upload cap per frame to eliminate hitches

        float heightScale = 1.0f;
        float terrainDetail = 1.0f;
        float mountainIntensity = 1.0f;
        float desertDistribution = 1.0f;
        float forestDensity = 1.0f;
        float vegetationDensity = 1.0f;
        float roadDensity = 1.0f;
        float landmarkDensity = 1.0f;       // Phase 9: density multiplier for cabins/houses/viewpoints
        float roadsidePropDensity = 1.0f;   // Phase 9: density multiplier for guardrails/fences/signs/poles
        float waterLevel = 0.0f;            // Ocean / coastal sea level (m)
        float snowLineY = 88.0f;            // Elevation where alpine snow blends smoothly in
        float skirtDepth = 2.0f;            // Small vertical edge skirt hiding LOD T-junction cracks

        float lod0MaxDist = 230.0f;
        float lod1MaxDist = 450.0f;
        float maxVisibleDist = 720.0f;
        float vegMaxDist = 340.0f;          // Phase 9: extended tree visibility with cheaper LOD1/LOD2
        float clutterMaxDist = 145.0f;      // Phase 9: distance cull for grass/wildflowers/logs
        float landmarkMaxDist = 520.0f;     // Phase 9: distance cull for cabins/houses/bridges

        bool enableRoads = true;
        bool enableWater = true;
        bool enableVegetation = true;
        bool enableRoadsideProps = true;    // Phase 9: guardrails, signs, fences, poles, bridges
        bool enableLandmarks = true;        // Phase 9: cabins, remote houses, villages, viewpoints
        bool enableBiomeAtmosphere = true;  // Phase 9: dynamic biome-aware fog & sun tinting
        bool biomeDebugMode = false;
        bool showChunkBounds = false;

        void sanitize() noexcept;
        [[nodiscard]] ChunkCoord worldToChunk(float wx, float wz) const noexcept;
        [[nodiscard]] Vec3 chunkOrigin(ChunkCoord c) const noexcept;
    };

    /// @brief Public struct BiomeParams declared in WorldGenConfig.hpp.
    struct BiomeParams
    {
        BiomeType type = BiomeType::Valley;
        float baseElevation = 10.0f;
        float reliefAmplitude = 20.0f;
        float treeDensity = 0.5f;
        float broadleafRatio = 0.25f;       // Phase 9: fraction of trees that are broadleaf vs pine
        float bushDensity = 0.5f;
        float rockDensity = 0.35f;
        float grassDensity = 0.6f;
        float wildflowerDensity = 0.15f;    // Phase 9: wildflower patch density
        float deadwoodDensity = 0.10f;      // Phase 9: fallen logs & dead snags
        Vec3 primaryColor{ 0.24f, 0.36f, 0.16f };
        Vec3 secondaryColor{ 0.38f, 0.32f, 0.20f };
        Vec3 rockColor{ 0.42f, 0.40f, 0.37f };
        Vec3 debugColor{ 0.2f, 0.8f, 0.2f };
        BiomeAtmosphere atmosphere{};       // Phase 9: biome-specific fog & lighting mood
    };

    // Phase 9: Cached climate sample to avoid duplicate noise evaluations per vertex/texel.
    /// @brief Public struct ClimateSample declared in WorldGenConfig.hpp.
    struct ClimateSample
    {
        float continentalness = 0.5f;
        float temperature = 0.5f;
        float moisture = 0.5f;
        float riverMask = 0.0f;
        float lakeMask = 0.0f;
        float ridgeChain = 0.0f;            // Tectonic mountain chain spine factor
    };

    /// @brief Public struct BiomeSample declared in WorldGenConfig.hpp.
    struct BiomeSample
    {
        BiomeType dominant = BiomeType::Valley;
        std::array<float, kBiomeCount> weights{}; // Normalized sum = 1.0
        float temperature = 0.5f;                 // 0 (cold) .. 1 (hot)
        float moisture = 0.5f;                    // 0 (dry) .. 1 (wet)
        float elevationHint = 0.0f;               // Approximate base elevation before road carving
    };

    /// @brief Public struct RoadQuery declared in WorldGenConfig.hpp.
    struct RoadQuery
    {
        bool nearRoad = false;
        RoadType type = RoadType::None;
        float distance = 1e9f;       // Horizontal distance from road centerline (m)
        float signedSide = 0.0f;     // + right of tangent, - left
        float roadY = 0.0f;          // Graded drivable road elevation (m)
        float halfWidth = 5.0f;      // Asphalt half-width (m)
        float shoulderWidth = 1.8f;  // Gravel shoulder width outside asphalt (m)
        float blendWidth = 14.0f;    // Smooth terrain transition beyond shoulder (m)
        float bankRad = 0.0f;        // Subtle banking angle
        bool isBridge = false;       // Phase 9: true when crossing river/low water
        Vec3 closestPoint{};
        Vec3 tangent{ 0.0f, 0.0f, -1.0f };
    };
}
