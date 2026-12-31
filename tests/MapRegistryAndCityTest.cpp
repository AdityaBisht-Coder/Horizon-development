#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"
#include "horizon/WorldGen/CityMapLoader.hpp"
#include "horizon/WorldGen/MapRegistry.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// Minimal headless link stubs so MapRegistryAndCityTest links without CoreCLR/Jolt.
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
}

int main()
{
    std::cout << "=== HORIZON DRIVE MAP REGISTRY & CITY LOADER TEST SUITE ===\n";

    // 1. Load config/maps directory
    MapRegistry reg;
    std::string err;
    const std::size_t count = reg.loadDirectory("config/maps", &err);
    std::cout << "  Loaded " << count << " map configs (available=" << reg.getAvailableCount() << ")\n";
    check(count >= 4, "Loaded >= 4 .hmap entries from config/maps/");
    check(reg.getAvailableCount() == 2, "Exactly 2 playable maps ready (city_lowpoly_01 + proc_living_world_01)");

    const MapDefinition* defCity = reg.findById("city_lowpoly_01");
    const MapDefinition* defProc = reg.findById("proc_living_world_01");
    const MapDefinition* defFutCity = reg.findById("city_02_harbor");
    const MapDefinition* defFutMtn = reg.findById("region_alpine_pass");
    const MapDefinition* defDefault = reg.getDefaultEntry();

    check(defCity != nullptr && defCity->available && defCity->isDefault && defCity->category == MapCategory::City,
          "city_lowpoly_01 is available, default, and category City");
    check(defDefault != nullptr && defDefault->id == "city_lowpoly_01",
          "getDefaultEntry() returns city_lowpoly_01");
    check(defProc != nullptr && defProc->available && !defProc->isDefault && defProc->category == MapCategory::ProceduralWorld,
          "proc_living_world_01 is available, non-default, and category ProceduralWorld");
    check(defFutCity != nullptr && !defFutCity->available,
          "Future city slot is present and marked unavailable (COMING SOON)");
    check(defFutMtn != nullptr && !defFutMtn->available,
          "Future mountain slot is present and marked unavailable (COMING SOON)");

    // 2. Duplicate ID rejection & invalid/missing file failure handling
    {
        MapDefinition dup = *defCity;
        check(!reg.registerEntry(dup), "Duplicate map ID rejected by MapRegistry");

        std::string missErr;
        check(!reg.loadFromFile("config/maps/does_not_exist.hmap", &missErr) && !missErr.empty(),
              "Missing .hmap file returns false with diagnostic error");
    }

    // 3. Invalid map load leaves loader clean & reports clear error
    {
        AssetManager assets;
        World world;
        CityMapLoader loader;
        MapDefinition bad{};
        bad.id = "bad_missing";
        bad.assetPath = "Game/does_not_exist.glb";
        bad.available = true;
        std::string loadErr;
        check(!loader.load(bad, assets, world, nullptr, &loadErr) && !loadErr.empty() && !loader.isLoaded() && world.getObjectCount() == 0,
              "CityMapLoader rejects missing GLB cleanly without leaking objects");
    }

    // 4. Built-in fallback registry
    {
        MapRegistry fallback;
        fallback.registerBuiltInDefaults();
        check(fallback.getEntries().size() >= 2 && fallback.getDefaultEntry() && fallback.getDefaultEntry()->id == "city_lowpoly_01",
              "registerBuiltInDefaults() provides city_lowpoly_01 default + procedural world");
    }

    // 5. Real Game/low_poly_city.glb load, metadata check, ground sampling, and leak-free unload/reload
    if (defCity && std::filesystem::exists(defCity->assetPath))
    {
        AssetManager assets;
        World world;
        CityMapLoader loader;

        // Place a sentinel object to simulate HorizonGT_Car and verify unload never touches it.
        const std::uint64_t carId = world.createObject("SentinelCar").getId();
        const std::size_t baseObjs = world.getObjectCount();
        const std::size_t baseTex = assets.getLoadedTextureCount();

        std::string cityErr;
        const bool ok1 = loader.load(*defCity, assets, world, nullptr, &cityErr);
        const std::size_t firstLoadObjs = world.getObjectCount();
        if (!ok1) std::cerr << "  City load error: " << cityErr << "\n";
        check(ok1 && loader.isLoaded(), "Real Game/low_poly_city.glb loaded successfully");

        const auto& st = loader.getStats();
        std::cout << "  [STATS] meshes=" << st.meshCount << " mats=" << st.materialCount
                  << " tris=" << st.triangleCount << " verts=" << st.vertexCount
                  << " roadTris=" << st.roadCollisionTris << " loadMs=" << st.loadMs
                  << " boundsMin=(" << st.worldBounds.min.x << "," << st.worldBounds.min.y << "," << st.worldBounds.min.z << ")"
                  << " boundsMax=(" << st.worldBounds.max.x << "," << st.worldBounds.max.y << "," << st.worldBounds.max.z << ")\n";

        check(st.meshCount == 50, "City GLB mesh count == 50");
        check(st.triangleCount == 346761, "City GLB triangle count == 346761");
        check(st.materialCount == 47, "City GLB unique material count == 47");
        check(st.roadCollisionTris > 1000, "City GLB produces > 1000 upward drivable road/ground triangles");
        const Vec3 sz = st.worldBounds.max - st.worldBounds.min;
        check(sz.x > 200.0f && sz.x < 300.0f && sz.z > 400.0f && sz.z < 500.0f,
              "Scaled city footprint matches expected ~249x448m");

        const float spawnGroundY = loader.sampleGroundHeight(defCity->spawnPosition.x, defCity->spawnPosition.z);
        std::cout << "  [GROUND] sampleGroundHeight(spawn) = " << spawnGroundY
                  << " (spawn.y=" << defCity->spawnPosition.y << ")\n";
        check(std::isfinite(spawnGroundY) && std::fabs(spawnGroundY) < 2.0f,
              "Street ground height at spawn is finite and near y=0m");

        loader.unload(assets, world, nullptr);
        check(!loader.isLoaded() && world.getObjectCount() == baseObjs && world.findObjectById(carId) != nullptr && assets.getLoadedTextureCount() == baseTex,
              "unload() removes 100% of city objects/textures while preserving sentinel car");

        // Reload cycle check (no duplicate objects)
        const bool ok2 = loader.load(*defCity, assets, world, nullptr, &cityErr);
        const std::size_t afterReload = world.getObjectCount();
        std::cout << "  [RELOAD] base=" << baseObjs << " firstLoad=" << firstLoadObjs
                  << " afterReload=" << afterReload << " (added=" << (afterReload - baseObjs) << ")\n";
        loader.unload(assets, world, nullptr);
        check(ok2 && afterReload == firstLoadObjs && afterReload >= baseObjs + 51 && world.getObjectCount() == baseObjs,
              "Reload -> unload cycle preserves exact object count (zero leaks or duplicates)");
    }
    else
    {
        check(false, "Game/low_poly_city.glb exists on disk");
    }

    std::cout << "=== RESULT: " << gPassed << " passed, " << gFailed << " failed ===\n";
    return gFailed == 0 ? 0 : 1;
}
