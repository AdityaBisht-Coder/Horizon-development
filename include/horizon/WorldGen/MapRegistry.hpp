/**
 * @file MapRegistry.hpp
 * @brief Playable map metadata discovery and registry.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace horizon::worldgen
{
    /// @brief Public enumeration MapCategory declared in MapRegistry.hpp.
    enum class MapCategory : std::uint8_t
    {
        City = 0,
        ProceduralWorld = 1,
        Mountain = 2,
        Forest = 3,
        Valley = 4,
        Desert = 5,
        Countryside = 6
    };

    [[nodiscard]] const char* mapCategoryToString(MapCategory category) noexcept;
    [[nodiscard]] bool parseMapCategory(const std::string& text, MapCategory& outCategory) noexcept;

    /// @brief Public enumeration MapColliderMode declared in MapRegistry.hpp.
    enum class MapColliderMode : std::uint8_t
    {
        AllSolidSplit = 0, // Split upward drivable surface (DryAsphalt) vs walls/buildings (Gravel) into 2 static Jolt bodies
        PerMeshSolid = 1,  // One static Jolt MeshShape per mesh
        RoadAndGround = 2, // Only horizontal drivable faces
        Procedural = 3     // Managed by ProceduralWorldManager chunks
    };

    [[nodiscard]] const char* mapColliderModeToString(MapColliderMode mode) noexcept;
    [[nodiscard]] bool parseMapColliderMode(const std::string& text, MapColliderMode& outMode) noexcept;

    // Data-driven entry describing a playable (or clearly marked future) Horizon Drive environment.
    // Adding a future city or geographical region only requires registering a new .hmap config.
    /// @brief Public struct MapDefinition declared in MapRegistry.hpp.
    struct MapDefinition
    {
        std::string id;
        std::string displayName;
        std::string description;
        MapCategory category = MapCategory::City;
        bool available = false;
        bool isDefault = false;

        std::string assetPath;         // GLB/glTF path for static maps (empty for procedural world)
        std::string previewImagePath;  // Optional preview PNG shown in World Selection Menu
        std::vector<std::string> tags; // Compact metadata chips displayed on card & detail panel

        // World placement transform for static maps
        Vec3 worldOffset{ 0.0f, 0.0f, 0.0f };
        Vec3 worldRotationDeg{ 0.0f, 0.0f, 0.0f };
        Vec3 worldScale{ 1.0f, 1.0f, 1.0f };

        // Vehicle spawn transform (world-space after map placement)
        Vec3 spawnPosition{ 0.0f, 0.35f, 0.0f };
        float spawnYawDeg = 0.0f;
        float spawnPitchDeg = 0.0f;

        // Procedural world settings (used when category == ProceduralWorld)
        std::uint64_t worldSeed = 19820601ULL;

        // Environment & atmosphere presets
        std::string skyboxPath = "assets/env/himalayan_dusk.hdr";
        Vec3 sunDirection{ 0.45f, -0.62f, 0.64f };
        Vec3 sunColor{ 1.0f, 0.94f, 0.84f };
        float sunIntensity = 2.0f;
        Vec3 fogColor{ 0.72f, 0.76f, 0.82f };
        float fogDensity = 0.0012f;
        float fogHeightBase = 16.0f;
        float fogHeightFalloff = 0.006f;
        float shadowDistance = 95.0f;
        float shadowBiasScale = 1.6f;
        float shadowNormalBias = 0.08f;
        float farPlane = 1600.0f;
        float exposure = 1.10f;
        float ambientIntensity = 0.56f;

        // Collision & surface metadata
        MapColliderMode colliderMode = MapColliderMode::AllSolidSplit;
        SurfaceMaterialType defaultSurface = SurfaceMaterialType::DryAsphalt;
        std::string skipMaterialName = "Background"; // Skip sky/backdrop dummy meshes from collision
    };

    /// @brief Public class MapRegistry declared in MapRegistry.hpp.
    class MapRegistry
    {
    public:
        void clear() noexcept;
        bool registerEntry(const MapDefinition& def);

        // Loads a single .hmap definition file.
        bool loadFromFile(const std::string& filepath, std::string* outError = nullptr);

        // Scans a directory for *.hmap files sorted deterministically by filename.
        std::size_t loadDirectory(const std::string& dirPath, std::string* outError = nullptr);

        // Fallback built-in defaults if config/maps/ is missing.
        void registerBuiltInDefaults();

        [[nodiscard]] const std::vector<MapDefinition>& getEntries() const noexcept { return entries; }
        [[nodiscard]] const MapDefinition* findById(const std::string& id) const noexcept;
        [[nodiscard]] const MapDefinition* getDefaultEntry() const noexcept;
        [[nodiscard]] std::size_t getAvailableCount() const noexcept;
        [[nodiscard]] bool empty() const noexcept { return entries.empty(); }

    private:
        std::vector<MapDefinition> entries;
    };
}
