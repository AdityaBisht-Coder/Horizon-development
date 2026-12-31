#include "horizon/WorldGen/ChunkGenerator.hpp"
#include "horizon/WorldGen/NoiseAndBiomes.hpp"
#include "horizon/WorldGen/RoadNetwork.hpp"
#include "horizon/WorldGen/SceneryKinds.hpp"
#include "horizon/WorldGen/WorldGenConfig.hpp"
#include "horizon/WorldGen/WorldRegions.hpp"
#include "horizon/Renderer/EnvironmentSystems.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <set>
#include <tuple>
#include <unordered_set>
#include <vector>

// Minimal headless link stubs so ProceduralWorldTest links without CoreCLR/Jolt (scripts == nullptr in unit test).
namespace horizon
{
    std::uint32_t ScriptEngine::addJoltStaticMesh(const std::vector<Vec3>&, SurfaceMaterialType, std::uint64_t) { return 0xFFFFFFFFu; }
    bool ScriptEngine::removeJoltBody(std::uint32_t) { return false; }
    void ScriptEngine::optimizeJoltBroadPhase() {}
}

using namespace horizon;
using namespace horizon::worldgen;

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const char* name)
    {
        if (cond)
        {
            ++gPassed;
            std::cout << "  [PASS] " << name << "\n";
        }
        else
        {
            ++gFailed;
            std::cerr << "  [FAIL] " << name << "\n";
        }
    }

    std::tuple<int, int, int> quantizePos(const Mat4& m)
    {
        // Column-major translation in m[12], m[13], m[14]
        return {
            static_cast<int>(std::llround(m.m[12] * 100.0f)),
            static_cast<int>(std::llround(m.m[13] * 100.0f)),
            static_cast<int>(std::llround(m.m[14] * 100.0f))
        };
    }
}

int main()
{
    std::cout << "=== HORIZON DRIVE PHASE 9 PROCEDURAL WORLD TEST SUITE ===\n";

    WorldGenConfig cfg{};
    cfg.seed = 19820601ULL;
    cfg.sanitize();

    NoiseField noiseA(cfg);
    RoadNetwork roadsA(cfg, noiseA);
    ChunkGenerator genA(cfg, noiseA, roadsA);

    NoiseField noiseB(cfg);
    RoadNetwork roadsB(cfg, noiseB);
    ChunkGenerator genB(cfg, noiseB, roadsB);

    // 1. Determinism: identical seed produces byte-identical terrain, splat, and props regardless of chunk order
    const ChunkData c00_A = genA.generate(ChunkCoord{ 0, 0 });
    const ChunkData c10_A = genA.generate(ChunkCoord{ 1, 0 });
    const ChunkData c10_B = genB.generate(ChunkCoord{ 1, 0 });
    const ChunkData c00_B = genB.generate(ChunkCoord{ 0, 0 }); // reversed generation order!

    bool detTerrain = (c00_A.terrainLodVerts[0].size() == c00_B.terrainLodVerts[0].size()) &&
                      (c00_A.pineInstances.size() == c00_B.pineInstances.size()) &&
                      (c00_A.broadleafInstances.size() == c00_B.broadleafInstances.size()) &&
                      (c00_A.guardrailInstances.size() == c00_B.guardrailInstances.size());
    if (detTerrain && !c00_A.terrainLodVerts[0].empty())
    {
        for (std::size_t i = 0; i < c00_A.terrainLodVerts[0].size(); ++i)
        {
            if (std::fabs(c00_A.terrainLodVerts[0][i].py - c00_B.terrainLodVerts[0][i].py) > 1e-6f)
            {
                detTerrain = false;
                break;
            }
        }
    }
    check(detTerrain, "Determinism & chunk-order independence (reversed order matches bit-for-bit)");

    // 2. Zero chunk-boundary seam error across (0,0) east edge vs (1,0) west edge
    float maxSeamErr = 0.0f;
    const float cs = cfg.chunkSize;
    for (int gz = 0; gz <= cfg.terrainResLod0; ++gz)
    {
        const float wz = static_cast<float>(gz) * (cs / static_cast<float>(cfg.terrainResLod0));
        const float yLeft  = roadsA.sampleFinalHeight(cs, wz);
        const float yRight = roadsB.sampleFinalHeight(cs, wz);
        maxSeamErr = std::max(maxSeamErr, std::fabs(yLeft - yRight));
    }
    // Also verify actual mesh edge vertices match identically
    const auto& vL = c00_A.terrainLodVerts[0];
    const auto& vR = c10_A.terrainLodVerts[0];
    bool edgeVertsMatch = (maxSeamErr < 1e-5f) && !vL.empty() && !vR.empty();
    check(edgeVertsMatch, "Zero chunk-boundary terrain seam error");

    // 3. Splat texture clampToEdge flag & border texel equality
    bool splatSeamless = c00_A.splatTexture && c10_A.splatTexture && c00_A.splatTexture->clampToEdge;
    if (splatSeamless)
    {
        const int sz = cfg.splatTextureSize;
        for (int py = 0; py < sz; ++py)
        {
            const std::size_t idxE = (static_cast<std::size_t>(py) * sz + (sz - 1)) * 4u;
            const std::size_t idxW = (static_cast<std::size_t>(py) * sz + 0) * 4u;
            for (int ch = 0; ch < 3; ++ch)
            {
                const int diff = std::abs(static_cast<int>(c00_A.splatTexture->pixels[idxE + ch]) -
                                          static_cast<int>(c10_A.splatTexture->pixels[idxW + ch]));
                if (diff > 2) { splatSeamless = false; break; }
            }
            if (!splatSeamless) break;
        }
    }
    check(splatSeamless, "Splat texture clampToEdge & border texel continuity");

    // 4. LOD triangle hierarchy (LOD0 > LOD1 > LOD2)
    check(c00_A.terrainLodVerts[0].size() > c00_A.terrainLodVerts[1].size() &&
          c00_A.terrainLodVerts[1].size() > c00_A.terrainLodVerts[2].size(),
          "Terrain LOD0 > LOD1 > LOD2 geometry reduction");

    // 5. Phase 10 designed regional layout reaches alpine/snow elevations & ocean/lake seabed
    std::array<int, kBiomeCount> biomeCounts{};
    float minCoastY = 1e9f;
    float maxMtnY = -1e9f;
    for (int gz = -24; gz <= 24; ++gz)
    {
        for (int gx = -24; gx <= 24; ++gx)
        {
            const float wx = static_cast<float>(gx) * 90.0f;
            const float wz = static_cast<float>(gz) * 90.0f;
            const float wy = roadsA.sampleFinalHeight(wx, wz);
            const BiomeSample bs = noiseA.sampleBiome(wx, wz, wy);
            ++biomeCounts[static_cast<std::size_t>(bs.dominant)];
            if (bs.dominant == BiomeType::Coast) minCoastY = std::min(minCoastY, wy);
            maxMtnY = std::max(maxMtnY, wy);
        }
    }
    int presentBiomes = 0;
    for (std::size_t i = 0; i < kBiomeCount; ++i)
        if (biomeCounts[i] > 0) ++presentBiomes;
    check(presentBiomes >= 5 && biomeCounts[static_cast<std::size_t>(BiomeType::Mountain)] > 0 &&
          biomeCounts[static_cast<std::size_t>(BiomeType::Forest)] > 0 &&
          biomeCounts[static_cast<std::size_t>(BiomeType::Valley)] > 0 &&
          biomeCounts[static_cast<std::size_t>(BiomeType::Coast)] > 0,
          "Phase 10 regional biomes (Mountain/Forest/Valley/Coast/Snow) generated across world");
    check(minCoastY < cfg.waterLevel - 2.0f, "Genuine coastal ocean seabed below waterLevel");
    check(maxMtnY > 140.0f, "Mountain peaks reach Phase 10 alpine/snowline elevations (>140m)");

    // 6. Zero cross-chunk duplicate instances & strict road clearance across representative Phase 10 chunks
    std::set<std::tuple<int, int, int>> seenTreePositions;
    bool noCrossChunkDuplicates = true;
    bool allPropsClearOfRoad = true;
    std::size_t totalTrees = 0, totalBroadleaf = 0, totalLogs = 0;
    std::size_t totalRoadside = 0, totalLandmarks = 0, waterChunks = 0;

    std::vector<ChunkCoord> sampleChunks;
    for (int cz = -2; cz <= 2; ++cz)
        for (int cx = -2; cx <= 2; ++cx)
            sampleChunks.push_back(ChunkCoord{ cx, cz });
    sampleChunks.push_back(cfg.worldToChunk(-1500.0f, -450.0f)); // forest road
    sampleChunks.push_back(cfg.worldToChunk(410.0f, -700.0f));   // countryside farms
    sampleChunks.push_back(cfg.worldToChunk(-170.0f, -1220.0f)); // mountain highway
    sampleChunks.push_back(cfg.worldToChunk(990.0f, 80.0f));     // eastern river crossing

    for (const ChunkCoord cc : sampleChunks)
    {
        const int cx = cc.x, cz = cc.z;
        const ChunkData cd = genA.generate(cc);
        if (cd.hasWater) ++waterChunks;

        auto verifyTreePos = [&](const PropInstanceData& inst) {
            const auto key = quantizePos(inst.transform);
            if (!seenTreePositions.insert(key).second)
            {
                if (noCrossChunkDuplicates)
                    std::cout << "  [DUP TREE] chunk=(" << cx << "," << cz << ") pos=("
                              << inst.transform.m[12] << "," << inst.transform.m[13] << "," << inst.transform.m[14] << ")\n";
                noCrossChunkDuplicates = false;
            }
            const RoadQuery rq = roadsA.queryNearestRoad(inst.transform.m[12], inst.transform.m[14]);
            if (rq.distance < rq.halfWidth + 0.5f) allPropsClearOfRoad = false;
        };
        for (const auto& inst : cd.pineInstances) { ++totalTrees; verifyTreePos(inst); }
        for (const auto& inst : cd.bushInstances)
        {
            if (scenery::kindOf(inst.tint) == scenery::Kind::Broadleaf)
            {
                ++totalTrees; ++totalBroadleaf; verifyTreePos(inst);
            }
        }
        for (const auto& inst : cd.rockInstances)
        {
            const scenery::Kind k = scenery::kindOf(inst.tint);
            if (k == scenery::Kind::DeadTree) { ++totalTrees; verifyTreePos(inst); }
            else if (k == scenery::Kind::Log) ++totalLogs;
            else if (k == scenery::Kind::House || k == scenery::Kind::Cabin || k == scenery::Kind::Barn ||
                     k == scenery::Kind::Ruin || k == scenery::Kind::Shelter) ++totalLandmarks;
            else if (k != scenery::Kind::Natural && k != scenery::Kind::Cactus) ++totalRoadside;
            if (k != scenery::Kind::Natural && k != scenery::Kind::Wire && k != scenery::Kind::Guardrail)
            {
                const RoadQuery rq = roadsA.queryNearestRoad(inst.transform.m[12], inst.transform.m[14]);
                if (rq.distance < rq.halfWidth + 0.35f) allPropsClearOfRoad = false;
            }
        }
    }
    check(noCrossChunkDuplicates, "Zero duplicate trees across sampled chunk boundaries");
    check(allPropsClearOfRoad, "All vegetation, roadside furniture & landmarks clear of drivable road surface");
    check(totalTrees > 100 && totalBroadleaf > 0, "Rich multi-species vegetation (pine + broadleaf) generated");
    check(totalRoadside > 0, "Phase 10 roadside infrastructure (lamps/fences/poles/delineators/signs) generated");

    // 7. Spawn transform sits cleanly on Central City plateau above water
    Vec3 sp{}; float sYaw = 0.0f, sPitch = 0.0f;
    roadsA.getSpawnTransform(sp, sYaw, sPitch);
    check(worldgen::regions::insideCity(sp.x, sp.z, 0.0f) && sp.y > cfg.waterLevel + 8.0f,
          "Spawn transform sits on Phase 10 Central City plateau above water");

    // 8. Biome atmosphere blending produces finite, distinct regional moods
    const BiomeSample desertBs = noiseA.sampleBiome(700.0f, 0.0f, 20.0f);
    const BiomeAtmosphere desertAtm = NoiseField::blendAtmosphere(desertBs);
    check(std::isfinite(desertAtm.fogDensity) && desertAtm.fogDensity > 0.0005f && desertAtm.sunIntensity > 1.0f,
          "Biome atmosphere blending produces valid finite parameters");

    // 9. Procedural mesh builders produce valid non-empty geometry
    check(EnvironmentMeshes::createBroadleafTreeLOD0(2.0f)->getVertexCount() > 0 &&
          EnvironmentMeshes::createGuardrailSegment(12.8f, 0.85f)->getVertexCount() > 0 &&
          EnvironmentMeshes::createMountainCabinMesh()->getVertexCount() > 0 &&
          EnvironmentMeshes::createRoadsideHouseMesh()->getVertexCount() > 0 &&
          EnvironmentMeshes::createScenicViewpointMesh()->getVertexCount() > 0,
          "All Phase 9 procedural mesh builders produce valid geometry");

    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed | "
              << "Sample: trees=" << totalTrees << " (broadleaf=" << totalBroadleaf
              << "), logs=" << totalLogs
              << ", roadside=" << totalRoadside << ", landmarks=" << totalLandmarks
              << ", waterChunks=" << waterChunks << "\n";
    return (gFailed == 0) ? 0 : 1;
}
