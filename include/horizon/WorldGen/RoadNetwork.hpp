/**
 * @file RoadNetwork.hpp
 * @brief Connected procedural road graph sampling and clearance helpers.
 */
#pragma once

#include "horizon/Scene/Mesh.hpp"
#include "horizon/WorldGen/NoiseAndBiomes.hpp"

#include <unordered_map>
#include <vector>

namespace horizon::worldgen
{
    /// @brief Public class RoadNetwork declared in RoadNetwork.hpp.
    class RoadNetwork
    {
    public:
        static constexpr float kSpatialCellSize = 64.0f;

        RoadNetwork(const WorldGenConfig& cfg, const NoiseField& noiseField);

        [[nodiscard]] RoadQuery queryNearestRoad(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleFinalHeight(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleFinalHeightWithClimate(float wx, float wz, const ClimateSample& cs) const noexcept;
        [[nodiscard]] Vec3 sampleFinalNormal(float wx, float wz, float eps = 1.0f) const noexcept;

        void getSpawnTransform(Vec3& outPos, float& outYawDeg, float& outPitchDeg) const noexcept;
        void evaluateLoop(float t01, Vec3& outPos, Vec3& outTangent, RoadType& outType) const noexcept;

        void buildChunkRoadGeometry(
            ChunkCoord coord,
            std::vector<Vertex>& outAsphaltVerts,
            std::vector<Vec3>& outAsphaltColTris
        ) const;

        // Phase 9: Expose arterial centerline evaluation for deterministic roadside furniture placement.
        [[nodiscard]] float evalArterialEWZ(float wx) const noexcept;
        [[nodiscard]] float evalArterialNSX(float wz) const noexcept;
        [[nodiscard]] float evalArterialEWY(float wx, float zCenter) const noexcept;
        [[nodiscard]] float evalArterialNSY(float xCenter, float wz) const noexcept;

        struct LoopSample
        {
            float x = 0.0f;
            float y = 0.0f;
            float z = 0.0f;
            float tx = 0.0f;
            float tz = -1.0f;
            RoadType type = RoadType::Valley;
        };

        [[nodiscard]] const std::vector<LoopSample>& getLoopTable() const noexcept { return loopTable; }

    private:
        [[nodiscard]] RoadType classifyRoadType(float wx, float wz, float y) const noexcept;
        void buildLoopTable();
        void queryArterialEW(float wx, float wz, RoadQuery& best) const noexcept;
        void queryArterialNS(float wx, float wz, RoadQuery& best) const noexcept;
        [[nodiscard]] float evalUnifiedArterialY(float wx, float wz, float yPrimary, bool isEW) const noexcept;

        WorldGenConfig config{};
        const NoiseField& noise;
        float phaseA = 0.0f;
        float phaseB = 0.0f;
        float phaseC = 0.0f;
        float loopRadius = 680.0f;
        std::vector<LoopSample> loopTable;
        std::unordered_map<ChunkCoord, std::vector<int>, ChunkCoordHash> loopCellIndex;
    };
}
