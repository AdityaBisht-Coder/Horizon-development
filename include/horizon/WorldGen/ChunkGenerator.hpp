/**
 * @file ChunkGenerator.hpp
 * @brief Deterministic terrain chunk, road strip, and prop instance generator (C++ library).
 */
#pragma once

#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/WorldGen/RoadNetwork.hpp"

#include <array>
#include <memory>
#include <vector>

namespace horizon::worldgen
{
    /// @brief Public struct PropInstanceData declared in ChunkGenerator.hpp.
    struct PropInstanceData
    {
        Mat4 transform{};
        Vec3 tint{ 1.0f, 1.0f, 1.0f };
    };

    /// @brief Public struct ChunkData declared in ChunkGenerator.hpp.
    struct ChunkData
    {
        ChunkCoord coord{};
        std::uint64_t worldSeed = 0;
        Vec3 origin{};
        float minY = 0.0f;
        float maxY = 0.0f;
        BiomeType dominantBiome = BiomeType::Valley;
        SurfaceMaterialType terrainSurface = SurfaceMaterialType::Grass;

        std::array<std::vector<Vertex>, 3> terrainLodVerts;
        std::vector<Vec3> terrainColTris;
        std::shared_ptr<TextureData> splatTexture;

        std::vector<Vertex> roadVerts;
        std::vector<Vec3> roadColTris;
        bool hasRoad = false;

        std::vector<Vertex> waterVerts;
        bool hasWater = false;

        // Phase 8 core vegetation & rocks
        std::vector<PropInstanceData> pineInstances;
        std::vector<PropInstanceData> bushInstances;
        std::vector<PropInstanceData> rockInstances;
        std::vector<PropInstanceData> grassInstances;

        // Phase 9: Richer vegetation
        std::vector<PropInstanceData> broadleafInstances;
        std::vector<PropInstanceData> deadTreeInstances;
        std::vector<PropInstanceData> fallenLogInstances;
        std::vector<PropInstanceData> wildflowerInstances;

        // Phase 9: Roadside furniture & infrastructure
        std::vector<PropInstanceData> guardrailInstances;
        std::vector<PropInstanceData> fenceInstances;
        std::vector<PropInstanceData> signInstances;
        std::vector<PropInstanceData> utilityPoleInstances;
        std::vector<PropInstanceData> bridgeRailingInstances;

        // Phase 9: Intelligent landmarks
        std::vector<PropInstanceData> cabinInstances;
        std::vector<PropInstanceData> houseInstances;
        std::vector<PropInstanceData> viewpointInstances;

        double generationMs = 0.0;
    };

    /// @brief Public class ChunkGenerator declared in ChunkGenerator.hpp.
    class ChunkGenerator
    {
    public:
        ChunkGenerator(const WorldGenConfig& cfg, const NoiseField& noiseRef, const RoadNetwork& roadRef);

        [[nodiscard]] ChunkData generate(ChunkCoord coord) const;

        [[nodiscard]] static std::shared_ptr<TextureData> createAsphaltTexture(int size = 256);
        [[nodiscard]] static std::shared_ptr<TextureData> createWaterTexture(int size = 128);

    private:
        // Phase 9: Single pre-sampled chunk field shared across LOD0/1/2, collision, and splat texture.
        struct HeightGridCache
        {
            int res = 0;
            int hn = 0; // res + 3 (1-cell halo on each side)
            std::vector<float> hHalo;
        };

        void sampleChunkHeightHalo(ChunkCoord coord, int res, HeightGridCache& outCache) const;

        void buildTerrainLodFromCache(
            ChunkCoord coord,
            const HeightGridCache& lod0Cache,
            int targetRes,
            std::vector<Vertex>& outVerts,
            float& outMinY,
            float& outMaxY,
            std::vector<Vec3>* outColTris
        ) const;

        void buildTerrainLod(
            ChunkCoord coord,
            int res,
            std::vector<Vertex>& outVerts,
            float& outMinY,
            float& outMaxY,
            std::vector<Vec3>* outColTris
        ) const;

        void buildSplatTexture(
            ChunkCoord coord,
            std::shared_ptr<TextureData>& outTex,
            BiomeType& outDominant
        ) const;

        void buildWaterGrid(ChunkCoord coord, float chunkMinY, std::vector<Vertex>& outVerts) const;
        void buildVegetation(ChunkCoord coord, ChunkData& data) const;
        void buildRoadsideObjects(ChunkCoord coord, ChunkData& data) const;
        void buildLandmarks(ChunkCoord coord, ChunkData& data) const;

        WorldGenConfig config{};
        const NoiseField& noise;
        const RoadNetwork& roads;
    };
}
