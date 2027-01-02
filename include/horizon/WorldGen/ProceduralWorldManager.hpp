/**
 * @file ProceduralWorldManager.hpp
 * @brief Chunk streaming/unloading manager integrating Jolt collision and instancing.
 */
#pragma once

#include "horizon/WorldGen/ChunkGenerator.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace horizon
{
    class AssetManager;
    class Mesh;
    class ScriptEngine;
    class World;
}

namespace horizon::worldgen
{
    /// @brief Public struct WorldStreamingStats declared in ProceduralWorldManager.hpp.
    struct WorldStreamingStats
    {
        std::uint64_t worldSeed = 0;
        ChunkCoord playerChunk{};
        float playerHeightY = 0.0f;
        BiomeType currentBiome = BiomeType::Valley;
        float distToRoad = 1e9f;
        RoadType nearestRoadType = RoadType::None;

        std::size_t loadedChunks = 0;
        std::size_t pendingChunks = 0;
        std::size_t readyQueueChunks = 0;
        std::size_t totalChunksGenerated = 0;
        std::size_t totalChunksUnloaded = 0;

        std::size_t activeTerrainVertices = 0;
        std::size_t activeTerrainTriangles = 0;
        std::size_t activeRoadTriangles = 0;
        std::size_t activeWaterChunks = 0;
        std::size_t activeInstances = 0;
        std::size_t activeVegetationInstances = 0;
        std::size_t activeRoadsideInstances = 0;
        std::size_t activeLandmarkInstances = 0;
        std::size_t activeJoltBodies = 0;

        double avgChunkGenMs = 0.0;
        double lastUpdateMs = 0.0;
        bool workerActive = false;
    };

    /// @brief Public struct WorldPropPalette declared in ProceduralWorldManager.hpp.
    struct WorldPropPalette
    {
        // Phase 8 core props
        std::shared_ptr<Mesh> pineLod0;
        std::shared_ptr<Mesh> pineLod1;
        std::shared_ptr<Mesh> pineLod2;
        std::string pineAlbedoMap;
        std::string pineMetallicMap;
        std::string pineRoughnessMap;

        std::shared_ptr<Mesh> bushMesh;
        std::string bushAlbedoMap;

        std::shared_ptr<Mesh> rockMesh;
        std::string rockAlbedoMap;

        std::shared_ptr<Mesh> grassMesh;

        // Phase 9: Extended vegetation meshes (procedural fallbacks built automatically if null)
        std::shared_ptr<Mesh> broadleafLod0;
        std::shared_ptr<Mesh> broadleafLod1;
        std::shared_ptr<Mesh> deadTreeMesh;
        std::shared_ptr<Mesh> fallenLogMesh;
        std::shared_ptr<Mesh> wildflowerMesh;

        // Phase 9: Roadside furniture meshes (optional GLB override or procedural fallback)
        std::shared_ptr<Mesh> guardrailMesh;
        std::string guardrailAlbedoMap;
        std::shared_ptr<Mesh> fenceMesh;
        std::shared_ptr<Mesh> signMesh;
        std::string signAlbedoMap;
        std::shared_ptr<Mesh> utilityPoleMesh;
        std::shared_ptr<Mesh> bridgeRailingMesh;

        // Phase 9: Landmark meshes (optional GLB override or procedural fallback)
        std::shared_ptr<Mesh> cabinMesh;
        std::string cabinAlbedoMap;
        std::shared_ptr<Mesh> houseMesh;
        std::string houseAlbedoMap;
        std::shared_ptr<Mesh> viewpointMesh;
    };

    /// @brief Public class ProceduralWorldManager declared in ProceduralWorldManager.hpp.
    class ProceduralWorldManager
    {
    public:
        static constexpr const char* kAsphaltTexKey = "horizon_world_asphalt";
        static constexpr const char* kWaterTexKey = "horizon_world_water";

        ProceduralWorldManager();
        ~ProceduralWorldManager();

        ProceduralWorldManager(const ProceduralWorldManager&) = delete;
        ProceduralWorldManager& operator=(const ProceduralWorldManager&) = delete;

        void initialize(
            const WorldGenConfig& cfg,
            AssetManager& assets,
            World& world,
            ScriptEngine* scripts,
            const WorldPropPalette& propPalette
        );

        void shutdown(AssetManager* assets, World* world, ScriptEngine* scripts);

        void regenerate(
            const WorldGenConfig& newCfg,
            AssetManager& assets,
            World& world,
            ScriptEngine* scripts,
            const Vec3& centerPos
        );

        void preloadAround(
            const Vec3& centerPos,
            int radiusChunks,
            AssetManager& assets,
            World& world,
            ScriptEngine* scripts
        );

        void update(
            const Vec3& playerPos,
            AssetManager& assets,
            World& world,
            ScriptEngine* scripts
        );

        void collectChunkBorderLines(std::vector<Vec3>& outLinePairs) const;

        [[nodiscard]] const WorldGenConfig& getConfig() const noexcept { return config; }
        [[nodiscard]] const WorldStreamingStats& getStats() const noexcept { return stats; }
        [[nodiscard]] const NoiseField& getNoise() const noexcept { return *noise; }
        [[nodiscard]] const RoadNetwork& getRoads() const noexcept { return *roads; }
        [[nodiscard]] bool isInitialized() const noexcept { return initialized; }

        // Phase 9: Query blended biome atmosphere at any world position (for dynamic sky/fog).
        [[nodiscard]] BiomeAtmosphere sampleAtmosphereAt(const Vec3& pos) const noexcept;

    private:
        struct LoadedChunk
        {
            ChunkCoord coord{};
            Vec3 origin{};
            float minY = 0.0f;
            float maxY = 0.0f;
            BiomeType dominantBiome = BiomeType::Valley;
            int currentLod = 0;

            std::string splatTexKey;
            std::array<std::shared_ptr<Mesh>, 3> terrainLodMeshes;

            std::uint64_t terrainObjId = 0;
            std::uint64_t roadObjId = 0;
            std::uint64_t waterObjId = 0;
            std::size_t roadTriangles = 0;

            // InstancedGroup names owned by this chunk (all cleanly removed in unloadChunk)
            std::vector<std::string> instancedGroupNames;
            std::size_t instanceCount = 0;
            std::size_t vegInstanceCount = 0;
            std::size_t roadsideInstanceCount = 0;
            std::size_t landmarkInstanceCount = 0;

            std::uint32_t joltTerrainBody = 0xFFFFFFFFu;
            std::uint32_t joltRoadBody = 0xFFFFFFFFu;
        };

        void startWorker();
        void stopWorker();
        void workerLoop();
        void enqueueChunk(ChunkCoord c);
        void ensureProceduralFallbackPalette();
        void uploadChunk(ChunkData&& data, AssetManager& assets, World& world, ScriptEngine* scripts);
        void unloadChunk(LoadedChunk& lc, AssetManager& assets, World& world, ScriptEngine* scripts);
        void updateLods(const Vec3& playerPos, World& world);
        void refreshStats(const Vec3& playerPos);

        WorldGenConfig config{};
        WorldPropPalette props{};
        std::unique_ptr<NoiseField> noise;
        std::unique_ptr<RoadNetwork> roads;
        std::unique_ptr<ChunkGenerator> generator;

        std::unordered_map<ChunkCoord, LoadedChunk, ChunkCoordHash> loaded;
        std::unordered_set<ChunkCoord, ChunkCoordHash> requested;

        std::thread worker;
        std::mutex queueMutex;
        std::condition_variable queueCv;
        std::deque<ChunkCoord> pendingQueue;
        std::deque<ChunkData> completedQueue;
        std::atomic<bool> stopFlag{ false };

        WorldStreamingStats stats{};
        double genMsAccum = 0.0;
        std::size_t genMsSamples = 0;
        bool initialized = false;
    };
}
