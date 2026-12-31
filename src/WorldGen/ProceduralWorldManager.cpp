#include "horizon/WorldGen/CityAndHorizon.hpp"
#include "horizon/WorldGen/ProceduralWorldManager.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"
#include "horizon/WorldGen/SceneryMeshes.hpp"

#include <map>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

namespace horizon::worldgen
{
    namespace
    {
        std::string chunkKey(const char* prefix, ChunkCoord c)
        {
            return std::string(prefix) + "_" + std::to_string(c.x) + "_" + std::to_string(c.z);
        }

        int selectTerrainLod(float dist, const WorldGenConfig& cfg) noexcept
        {
            if (dist <= cfg.lod0MaxDist) return 0;
            if (dist <= cfg.lod1MaxDist) return 1;
            return 2;
        }

        constexpr const char* kSceneryPaletteKey = "wg_scenery_palette";

        // Groups added in Phase 9 have no name field in LoadedChunk, so they are tracked here.
        // Touched only by the main thread (uploadChunk / unloadChunk).
        std::set<std::pair<const World*, std::string>>& extraGroups()
        {
            static std::set<std::pair<const World*, std::string>> groups;
            return groups;
        }

        std::shared_ptr<Mesh> broadleafMesh(int level)
        {
            static std::shared_ptr<Mesh> meshes[2];
            if (!meshes[level])
                meshes[level] = std::make_shared<Mesh>(scenery::buildBroadleaf(level), MeshType::CustomObj,
                                                       "builtin:wg_broadleaf_l" + std::to_string(level));
            return meshes[level];
        }

        const std::vector<Vertex>& sceneryModel(scenery::Kind kind, int variant)
        {
            static std::vector<Vertex> models[static_cast<int>(scenery::Kind::Count)][4];
            auto& m = models[static_cast<int>(kind)][variant & 3];
            if (m.empty()) m = scenery::buildModel(kind, variant);
            return m;
        }

        // Merge one scenery instance into a chunk-local mesh.
        void bake(std::vector<Vertex>& out, const PropInstanceData& inst, scenery::Kind kind, const Vec3& origin)
        {
            const float shade = scenery::shadeOf(inst.tint);
            const float* m = inst.transform.data();
            const Vec3 x(m[0], m[1], m[2]), y(m[4], m[5], m[6]), z(m[8], m[9], m[10]);
            const Vec3 t = Vec3(m[12], m[13], m[14]) - origin;
            // Normals transform by the cofactor matrix, which stays right under non-uniform scale.
            const Vec3 nx = y.cross(z), ny = z.cross(x), nz = x.cross(y);
            for (const Vertex& v : sceneryModel(kind, static_cast<int>(shade)))
            {
                const Vec3 p = t + x * v.px + y * v.py + z * v.pz;
                const Vec3 n = (nx * v.nx + ny * v.ny + nz * v.nz).normalized();
                out.push_back(Vertex{ p.x, p.y, p.z, n.x, n.y, n.z, v.u, v.v });
            }
        }
    }

    ProceduralWorldManager::ProceduralWorldManager() = default;

    ProceduralWorldManager::~ProceduralWorldManager()
    {
        stopWorker();
    }

    namespace
    {
        constexpr const char* kCityPaletteKey = "wg_city_palette";
        constexpr const char* kFarPaletteKey = "wg_far_palette";

        struct Permanent { std::vector<std::string> groups; std::uint64_t cityObject = 0; std::uint32_t cityBody = 0xFFFFFFFFu; };
        std::map<const World*, Permanent>& permanent()
        {
            static std::map<const World*, Permanent> store;       // main thread only
            return store;
        }

        // The city and the horizon live as long as the world does; they are culled, never streamed.
        void addPermanentScenery(AssetManager& assets, World& world, ScriptEngine* scripts, const RoadNetwork& roads)
        {
            Permanent& keep = permanent()[&world];
            auto add = [&](const std::string& name, const char* category, const landmass::Tile& tile, const char* texture,
                           LODGroup lg) {
                InstancedGroup& g = world.createInstancedGroup(name);
                g.setCategory(category);
                g.setLODGroup(lg);
                auto& m = g.getMaterial();
                m.usePBR = true;
                m.albedoMap = texture;
                m.roughness = 0.86f;
                Mat4 at = Mat4::identity();
                at.m[12] = tile.centre.x; at.m[13] = tile.centre.y; at.m[14] = tile.centre.z;
                g.addInstance(at, Vec3(1.0f, 1.0f, 1.0f), true);
                keep.groups.push_back(name);
            };

            landmass::City city;
            if (landmass::loadCity(city))
            {
                assets.registerTexture(kCityPaletteKey, city.palette);
                for (std::size_t i = 0; i < city.tiles.size(); ++i)
                {
                    landmass::Tile& tile = city.tiles[i];
                    const std::string name = "WG_City_" + std::to_string(i);
                    LODGroup lg;
                    lg.hysteresis = 8.0f;
                    lg.maxRenderDistance = 2600.0f;
                    // LOD1 in the file saves little, so only full detail and the far shell are uploaded.
                    const float reach[3] = { 220.0f, 220.0f, 2600.0f };
                    for (int l : { 0, 2 })
                        if (!tile.lods[l].empty())
                            lg.levels.push_back(LODLevel{ std::make_shared<Mesh>(std::move(tile.lods[l]), MeshType::CustomObj,
                                                                                 name + "_l" + std::to_string(l)), reach[l] });
                    if (!lg.levels.empty()) add(name, "city", tile, kCityPaletteKey, lg);
                }
                if (scripts && !city.collision.empty())
                {
                    keep.cityObject = world.createObject("WG_CityCollider").getId();
                    keep.cityBody = scripts->addJoltStaticMesh(city.collision, SurfaceMaterialType::DryAsphalt, keep.cityObject);
                }
            }

            assets.registerTexture(kFarPaletteKey, landmass::horizonPalette());
            std::vector<landmass::Tile> far = landmass::buildHorizon(roads);
            for (std::size_t i = 0; i < far.size(); ++i)
            {
                const std::string name = "WG_Horizon_" + std::to_string(i);
                LODGroup lg;
                lg.maxRenderDistance = 6000.0f;
                lg.levels.push_back(LODLevel{ std::make_shared<Mesh>(std::move(far[i].lods[0]), MeshType::CustomObj, name), 6000.0f });
                add(name, "horizon", far[i], kFarPaletteKey, lg);
            }
        }

        void removePermanentScenery(AssetManager& assets, World& world, ScriptEngine* scripts)
        {
            const auto it = permanent().find(&world);
            if (it == permanent().end()) return;
            for (const auto& name : it->second.groups) world.removeInstancedGroup(name);
            if (scripts && it->second.cityBody != 0xFFFFFFFFu) scripts->removeJoltBody(it->second.cityBody);
            if (it->second.cityObject) world.removeObject(it->second.cityObject);
            assets.removeTexture(kCityPaletteKey);
            assets.removeTexture(kFarPaletteKey);
            permanent().erase(it);
        }
    }

    void ProceduralWorldManager::initialize(
        const WorldGenConfig& cfg,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts,
        const WorldPropPalette& propPalette
    )
    {
        shutdown(&assets, &world, scripts);
        config = cfg;
        config.sanitize();
        props = propPalette;

        noise = std::make_unique<NoiseField>(config);
        roads = std::make_unique<RoadNetwork>(config, *noise);
        generator = std::make_unique<ChunkGenerator>(config, *noise, *roads);

        // Register shared procedural textures once on the GL/main thread (zero per-frame uploads).
        assets.registerTexture(kAsphaltTexKey, ChunkGenerator::createAsphaltTexture(256));
        assets.registerTexture(kWaterTexKey, ChunkGenerator::createWaterTexture(128));
        assets.registerTexture(kSceneryPaletteKey, scenery::createPaletteTexture());

        stats = WorldStreamingStats{};
        stats.worldSeed = config.seed;
        genMsAccum = 0.0;
        genMsSamples = 0;
        addPermanentScenery(assets, world, scripts, *roads);
        initialized = true;
        startWorker();
    }

    void ProceduralWorldManager::startWorker()
    {
        stopFlag.store(false, std::memory_order_release);
        worker = std::thread([this]() { workerLoop(); });
        stats.workerActive = true;
    }

    void ProceduralWorldManager::stopWorker()
    {
        stopFlag.store(true, std::memory_order_release);
        queueCv.notify_all();
        if (worker.joinable()) worker.join();
        stats.workerActive = false;
    }

    void ProceduralWorldManager::workerLoop()
    {
        while (!stopFlag.load(std::memory_order_acquire))
        {
            ChunkCoord next{};
            bool hasWork = false;
            {
                std::unique_lock<std::mutex> lock(queueMutex);
                queueCv.wait(lock, [this]() {
                    return stopFlag.load(std::memory_order_acquire) || !pendingQueue.empty();
                });
                if (stopFlag.load(std::memory_order_acquire)) break;
                if (!pendingQueue.empty())
                {
                    next = pendingQueue.front();
                    pendingQueue.pop_front();
                    hasWork = true;
                }
            }
            if (hasWork && generator)
            {
                ChunkData data = generator->generate(next);
                {
                    std::lock_guard<std::mutex> lock(queueMutex);
                    if (!stopFlag.load(std::memory_order_acquire))
                        completedQueue.push_back(std::move(data));
                }
            }
        }
    }

    void ProceduralWorldManager::enqueueChunk(ChunkCoord c)
    {
        if (loaded.find(c) != loaded.end() || requested.find(c) != requested.end()) return;
        requested.insert(c);
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            pendingQueue.push_back(c);
        }
        queueCv.notify_one();
    }

    void ProceduralWorldManager::shutdown(AssetManager* assets, World* world, ScriptEngine* scripts)
    {
        stopWorker();
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            pendingQueue.clear();
            completedQueue.clear();
        }
        requested.clear();
        if (assets && world)
        {
            removePermanentScenery(*assets, *world, scripts);
            for (auto& kv : loaded)
                unloadChunk(kv.second, *assets, *world, scripts);
        }
        loaded.clear();
        stats.loadedChunks = 0;
        stats.pendingChunks = 0;
        stats.readyQueueChunks = 0;
        stats.activeTerrainVertices = 0;
        stats.activeTerrainTriangles = 0;
        stats.activeRoadTriangles = 0;
        stats.activeWaterChunks = 0;
        stats.activeInstances = 0;
        stats.activeJoltBodies = 0;
        initialized = false;
    }

    void ProceduralWorldManager::regenerate(
        const WorldGenConfig& newCfg,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts,
        const Vec3& centerPos
    )
    {
        WorldPropPalette savedProps = props;
        initialize(newCfg, assets, world, scripts, savedProps);
        preloadAround(centerPos, config.syncSpawnRadiusChunks, assets, world, scripts);
    }

    void ProceduralWorldManager::preloadAround(
        const Vec3& centerPos,
        int radiusChunks,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts
    )
    {
        if (!initialized || !generator) return;
        const ChunkCoord center = config.worldToChunk(centerPos.x, centerPos.z);
        const int r = std::max(0, radiusChunks);
        bool addedJolt = false;
        for (int dz = -r; dz <= r; ++dz)
        {
            for (int dx = -r; dx <= r; ++dx)
            {
                const ChunkCoord c{ center.x + dx, center.z + dz };
                if (loaded.find(c) != loaded.end()) continue;
                ChunkData data = generator->generate(c);
                uploadChunk(std::move(data), assets, world, scripts);
                addedJolt = true;
            }
        }
        if (addedJolt && scripts) scripts->optimizeJoltBroadPhase();
        updateLods(centerPos, world);
        refreshStats(centerPos);
    }

    void ProceduralWorldManager::uploadChunk(
        ChunkData&& data,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts
    )
    {
        const ChunkCoord c = data.coord;
        requested.erase(c);
        if (loaded.find(c) != loaded.end()) return;

        LoadedChunk lc{};
        lc.coord = c;
        lc.origin = data.origin;
        lc.minY = data.minY;
        lc.maxY = data.maxY;
        lc.dominantBiome = data.dominantBiome;

        // 1. Register chunk multi-biome splat albedo texture
        lc.splatTexKey = chunkKey("wg_splat", c);
        if (data.splatTexture) assets.registerTexture(lc.splatTexKey, data.splatTexture);

        // 2. Build LOD0/LOD1/LOD2 meshes (shared across chunk's lifetime — zero re-uploads!)
        for (int l = 0; l < 3; ++l)
        {
            if (!data.terrainLodVerts[static_cast<std::size_t>(l)].empty())
            {
                lc.terrainLodMeshes[static_cast<std::size_t>(l)] = std::make_shared<Mesh>(
                    std::move(data.terrainLodVerts[static_cast<std::size_t>(l)]),
                    MeshType::CustomObj,
                    chunkKey("wg_tmesh", c) + "_l" + std::to_string(l)
                );
            }
        }

        // 3. Create terrain GameObject
        GameObject& tObj = world.createObject(chunkKey("WG_Terrain", c));
        tObj.getTransform().position = lc.origin;
        tObj.setMesh(lc.terrainLodMeshes[0]);
        auto& tm = tObj.getMaterial();
        tm.usePBR = true;
        tm.color = Vec3(1.0f, 1.0f, 1.0f);
        tm.albedoMap = lc.splatTexKey;
        tm.metallic = 0.0f;
        tm.roughness = (data.dominantBiome == BiomeType::Snow) ? 0.72f : 0.90f;
        lc.terrainObjId = tObj.getId();
        lc.currentLod = 0;

        // 4. Optional road ribbon GameObject
        if (data.hasRoad && !data.roadVerts.empty())
        {
            auto rMesh = std::make_shared<Mesh>(std::move(data.roadVerts), MeshType::CustomObj, chunkKey("wg_rmesh", c));
            lc.roadTriangles = rMesh->getTriangleCount();
            GameObject& rObj = world.createObject(chunkKey("WG_Road", c));
            rObj.setMesh(rMesh);
            auto& rm = rObj.getMaterial();
            rm.usePBR = true;
            rm.color = Vec3(1.0f, 1.0f, 1.0f);
            rm.albedoMap = kAsphaltTexKey;
            rm.metallic = 0.0f;
            rm.roughness = 0.84f;
            lc.roadObjId = rObj.getId();
        }

        // 5. Optional lightweight translucent water plane
        if (data.hasWater && !data.waterVerts.empty())
        {
            auto wMesh = std::make_shared<Mesh>(std::move(data.waterVerts), MeshType::CustomObj, chunkKey("wg_wmesh", c));
            GameObject& wObj = world.createObject(chunkKey("WG_Water", c));
            wObj.getTransform().position = lc.origin;
            wObj.setMesh(wMesh);
            auto& wm = wObj.getMaterial();
            wm.usePBR = true;
            // Colour and opacity by depth are painted into the water texture.
            wm.color = Vec3(1.0f, 1.0f, 1.0f);
            wm.albedoMap = kWaterTexKey;
            wm.alpha = 1.0f;
            wm.alphaMode = AlphaMode::Blend;
            wm.transparent = true;
            wm.metallic = 0.08f;
            wm.roughness = 0.09f;
            wm.doubleSided = true;
            lc.waterObjId = wObj.getId();
        }

        // 6. GPU-instanced biome vegetation & rock batches (zero per-object draw calls!)
        if (!data.pineInstances.empty() && props.pineLod0)
        {
            const std::string pgName = chunkKey("WG_Pines", c);
            lc.instancedGroupNames.push_back(pgName);
            InstancedGroup& pg = world.createInstancedGroup(pgName);
            pg.setCategory("trees");
            LODGroup lg;
            lg.hysteresis = 5.0f;
            lg.maxRenderDistance = config.vegMaxDist + 100.0f;
            lg.levels.push_back(LODLevel{ props.pineLod0, 75.0f });
            Material lodMat;
            lodMat.usePBR = true;
            lodMat.color = Vec3(0.14f, 0.22f, 0.13f);
            lodMat.roughness = 0.90f;
            lodMat.doubleSided = true;
            if (props.pineLod1) lg.levels.push_back(LODLevel{ props.pineLod1, 230.0f, true, lodMat });
            if (props.pineLod2) lg.levels.push_back(LODLevel{ props.pineLod2, config.vegMaxDist + 100.0f, true, lodMat });
            pg.setLODGroup(lg);
            auto& pm = pg.getMaterial();
            pm.usePBR = true;
            pm.albedoMap = props.pineAlbedoMap;
            pm.metallicMap = props.pineMetallicMap;
            pm.roughnessMap = props.pineRoughnessMap;
            pm.alphaMode = AlphaMode::Mask;
            pm.alphaCutoff = 0.42f;
            pm.doubleSided = true;
            pm.roughness = 0.88f;
            for (const auto& inst : data.pineInstances) pg.addInstance(inst.transform, inst.tint, true);
            lc.instanceCount += data.pineInstances.size();
        }

        if (!data.bushInstances.empty() && props.bushMesh)
        {
            const std::string bgName = chunkKey("WG_Bushes", c);
            lc.instancedGroupNames.push_back(bgName);
            InstancedGroup& bg = world.createInstancedGroup(bgName);
            bg.setCategory("bushes");
            bg.setMesh(props.bushMesh, std::min(120.0f, config.vegMaxDist));
            bg.setCastShadows(false);
            bg.getMaterial().albedoMap = props.bushAlbedoMap;
            bg.getMaterial().roughness = 0.90f;
            bg.getMaterial().alphaMode = AlphaMode::Mask;
            bg.getMaterial().alphaCutoff = 0.40f;
            bg.getMaterial().doubleSided = true;
            for (const auto& inst : data.bushInstances)
            {
                if (scenery::kindOf(inst.tint) != scenery::Kind::Natural) continue;
                bg.addInstance(inst.transform, inst.tint, true);
                ++lc.instanceCount;
            }
        }

        if (!data.rockInstances.empty() && props.rockMesh)
        {
            const std::string rgName = chunkKey("WG_Rocks", c);
            lc.instancedGroupNames.push_back(rgName);
            InstancedGroup& rg = world.createInstancedGroup(rgName);
            rg.setCategory("rocks");
            rg.setMesh(props.rockMesh, std::min(230.0f, config.vegMaxDist));
            rg.getMaterial().albedoMap = props.rockAlbedoMap;
            rg.getMaterial().roughness = 0.92f;
            for (const auto& inst : data.rockInstances)
            {
                if (scenery::kindOf(inst.tint) != scenery::Kind::Natural) continue;
                rg.addInstance(inst.transform, inst.tint, true);
                ++lc.instanceCount;
            }
        }

        if (!data.grassInstances.empty() && props.grassMesh)
        {
            const std::string ggName = chunkKey("WG_Grass", c);
            lc.instancedGroupNames.push_back(ggName);
            InstancedGroup& gg = world.createInstancedGroup(ggName);
            gg.setCategory("grass");
            gg.setMesh(props.grassMesh, 90.0f);
            gg.setCastShadows(false);
            gg.getMaterial().color = Vec3(0.28f, 0.38f, 0.19f);
            gg.getMaterial().roughness = 0.92f;
            gg.getMaterial().doubleSided = true;
            for (const auto& inst : data.grassInstances) gg.addInstance(inst.transform, inst.tint, true);
            lc.instanceCount += data.grassInstances.size();
        }

        // 6b. Broadleaf trees (two LODs) and all static scenery merged into one mesh per chunk.
        std::vector<const PropInstanceData*> broadleaves;
        for (const auto& inst : data.bushInstances)
            if (scenery::kindOf(inst.tint) == scenery::Kind::Broadleaf) broadleaves.push_back(&inst);
        if (!broadleaves.empty())
        {
            const std::string name = chunkKey("WG_Broadleaf", c);
            InstancedGroup& tg = world.createInstancedGroup(name);
            extraGroups().insert({ &world, name });
            tg.setCategory("trees");
            LODGroup lg;
            lg.hysteresis = 5.0f;
            lg.maxRenderDistance = config.vegMaxDist;
            lg.levels.push_back(LODLevel{ broadleafMesh(0), 70.0f });
            lg.levels.push_back(LODLevel{ broadleafMesh(1), config.vegMaxDist });
            tg.setLODGroup(lg);
            auto& tm2 = tg.getMaterial();
            tm2.usePBR = true;
            tm2.albedoMap = kSceneryPaletteKey;
            tm2.roughness = 0.90f;
            for (const PropInstanceData* inst : broadleaves)
                tg.addInstance(inst->transform, Vec3(scenery::shadeOf(inst->tint), inst->tint.y, inst->tint.z), true);
            lc.instanceCount += broadleaves.size();
        }

        std::vector<Vertex> baked;
        for (const auto& inst : data.rockInstances)
        {
            const scenery::Kind kind = scenery::kindOf(inst.tint);
            if (kind == scenery::Kind::Natural) continue;
            bake(baked, inst, kind, data.origin);
            ++lc.instanceCount;
        }
        if (!baked.empty())
        {
            const std::string name = chunkKey("WG_Scenery", c);
            InstancedGroup& sg = world.createInstancedGroup(name);
            extraGroups().insert({ &world, name });
            sg.setCategory("scenery");
            sg.setMesh(std::make_shared<Mesh>(std::move(baked), MeshType::CustomObj, chunkKey("wg_smesh", c)),
                       config.vegMaxDist + 120.0f);
            auto& sm = sg.getMaterial();
            sm.usePBR = true;
            sm.albedoMap = kSceneryPaletteKey;
            sm.roughness = 0.85f;
            Mat4 at = Mat4::identity();
            at.m[12] = data.origin.x; at.m[13] = data.origin.y; at.m[14] = data.origin.z;
            sg.addInstance(at, Vec3(1.0f, 1.0f, 1.0f), true);
        }

        // 7. Static Jolt terrain & asphalt road colliders (incremental per-chunk insertion!)
        if (scripts)
        {
            if (!data.terrainColTris.empty())
                lc.joltTerrainBody = scripts->addJoltStaticMesh(data.terrainColTris, data.terrainSurface, lc.terrainObjId);
            if (!data.roadColTris.empty())
                lc.joltRoadBody = scripts->addJoltStaticMesh(data.roadColTris, SurfaceMaterialType::DryAsphalt, lc.roadObjId);
        }

        genMsAccum += data.generationMs;
        ++genMsSamples;
        ++stats.totalChunksGenerated;
        loaded.emplace(c, std::move(lc));
    }

    void ProceduralWorldManager::unloadChunk(
        LoadedChunk& lc,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts
    )
    {
        if (scripts)
        {
            if (lc.joltTerrainBody != 0xFFFFFFFFu) { scripts->removeJoltBody(lc.joltTerrainBody); lc.joltTerrainBody = 0xFFFFFFFFu; }
            if (lc.joltRoadBody != 0xFFFFFFFFu)    { scripts->removeJoltBody(lc.joltRoadBody);    lc.joltRoadBody = 0xFFFFFFFFu; }
        }
        if (lc.terrainObjId != 0) { world.removeObject(lc.terrainObjId); lc.terrainObjId = 0; }
        if (lc.roadObjId != 0)    { world.removeObject(lc.roadObjId);    lc.roadObjId = 0; }
        if (lc.waterObjId != 0)   { world.removeObject(lc.waterObjId);   lc.waterObjId = 0; }
        for (const std::string& grpName : lc.instancedGroupNames)
            if (!grpName.empty()) world.removeInstancedGroup(grpName);
        lc.instancedGroupNames.clear();
        for (const char* prefix : { "WG_Broadleaf", "WG_Scenery" })
        {
            const auto it = extraGroups().find({ &world, chunkKey(prefix, lc.coord) });
            if (it == extraGroups().end()) continue;
            world.removeInstancedGroup(it->second);
            extraGroups().erase(it);
        }
        if (!lc.splatTexKey.empty())  { assets.removeTexture(lc.splatTexKey);        lc.splatTexKey.clear(); }
        ++stats.totalChunksUnloaded;
    }

    void ProceduralWorldManager::updateLods(const Vec3& playerPos, World& world)
    {
        const float half = config.chunkSize * 0.5f;
        for (auto& kv : loaded)
        {
            LoadedChunk& lc = kv.second;
            const float dx = (lc.origin.x + half) - playerPos.x;
            const float dz = (lc.origin.z + half) - playerPos.z;
            const float dist = std::hypot(dx, dz);
            const int targetLod = selectTerrainLod(dist, config);
            if (targetLod != lc.currentLod && lc.terrainLodMeshes[static_cast<std::size_t>(targetLod)])
            {
                if (GameObject* go = world.findObjectById(lc.terrainObjId))
                {
                    go->setMesh(lc.terrainLodMeshes[static_cast<std::size_t>(targetLod)]);
                    lc.currentLod = targetLod;
                }
            }
        }
    }

    void ProceduralWorldManager::update(
        const Vec3& playerPos,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts
    )
    {
        if (!initialized) return;
        const auto t0 = std::chrono::steady_clock::now();
        const ChunkCoord center = config.worldToChunk(playerPos.x, playerPos.z);

        // 1. Prioritize closest missing chunks within loadRadiusChunks for background generation
        std::vector<std::pair<int, ChunkCoord>> toRequest;
        const int lr = config.loadRadiusChunks;
        for (int dz = -lr; dz <= lr; ++dz)
        {
            for (int dx = -lr; dx <= lr; ++dx)
            {
                const ChunkCoord c{ center.x + dx, center.z + dz };
                if (loaded.find(c) == loaded.end() && requested.find(c) == requested.end())
                    toRequest.push_back({ dx * dx + dz * dz, c });
            }
        }
        std::sort(toRequest.begin(), toRequest.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& item : toRequest) enqueueChunk(item.second);

        // 2. Upload up to maxUploadsPerFrame completed chunks from worker thread
        bool broadPhaseDirty = false;
        int uploaded = 0;
        while (uploaded < config.maxUploadsPerFrame)
        {
            ChunkData ready{};
            bool got = false;
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                if (!completedQueue.empty())
                {
                    ready = std::move(completedQueue.front());
                    completedQueue.pop_front();
                    got = true;
                }
            }
            if (!got) break;
            const int ddx = std::abs(ready.coord.x - center.x);
            const int ddz = std::abs(ready.coord.z - center.z);
            if (std::max(ddx, ddz) > config.unloadRadiusChunks)
            {
                requested.erase(ready.coord);
                continue;
            }
            uploadChunk(std::move(ready), assets, world, scripts);
            broadPhaseDirty = true;
            ++uploaded;
        }

        // 3. Unload chunks beyond unloadRadiusChunks (hysteresis prevents thrashing)
        std::vector<ChunkCoord> toUnload;
        for (const auto& kv : loaded)
        {
            const int ddx = std::abs(kv.first.x - center.x);
            const int ddz = std::abs(kv.first.z - center.z);
            if (std::max(ddx, ddz) > config.unloadRadiusChunks)
                toUnload.push_back(kv.first);
        }
        for (ChunkCoord uc : toUnload)
        {
            auto it = loaded.find(uc);
            if (it != loaded.end())
            {
                unloadChunk(it->second, assets, world, scripts);
                loaded.erase(it);
                broadPhaseDirty = true;
            }
        }

        if (broadPhaseDirty && scripts) scripts->optimizeJoltBroadPhase();

        // 4. Update terrain LOD meshes based on player distance
        updateLods(playerPos, world);

        // Gentle swell: all water planes rise and fall together, so shorelines move without
        // seams between chunks. Purely visual; water has no collider.
        const float seconds = std::chrono::duration<float>(t0.time_since_epoch() % std::chrono::seconds(6)).count();
        const float swell = 0.05f * std::sin(seconds * (6.2831853f / 6.0f));
        for (const auto& kv : loaded)
        {
            if (kv.second.waterObjId == 0) continue;
            if (GameObject* water = world.findObjectById(kv.second.waterObjId))
                water->getTransform().position.y = kv.second.origin.y + swell;
        }

        const auto t1 = std::chrono::steady_clock::now();
        stats.lastUpdateMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        refreshStats(playerPos);
    }

    void ProceduralWorldManager::refreshStats(const Vec3& playerPos)
    {
        stats.worldSeed = config.seed;
        stats.playerChunk = config.worldToChunk(playerPos.x, playerPos.z);
        stats.playerHeightY = roads->sampleFinalHeight(playerPos.x, playerPos.z);
        stats.currentBiome = noise->sampleBiome(playerPos.x, playerPos.z, stats.playerHeightY).dominant;
        const RoadQuery rq = roads->queryNearestRoad(playerPos.x, playerPos.z);
        stats.distToRoad = rq.distance;
        stats.nearestRoadType = rq.type;
        stats.loadedChunks = loaded.size();
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            stats.pendingChunks = pendingQueue.size();
            stats.readyQueueChunks = completedQueue.size();
        }
        stats.avgChunkGenMs = (genMsSamples > 0) ? (genMsAccum / static_cast<double>(genMsSamples)) : 0.0;

        std::size_t verts = 0, tris = 0, rTris = 0, wChunks = 0, inst = 0, jBodies = 0;
        for (const auto& kv : loaded)
        {
            const LoadedChunk& lc = kv.second;
            const int l = std::clamp(lc.currentLod, 0, 2);
            if (const auto& m = lc.terrainLodMeshes[static_cast<std::size_t>(l)])
            {
                verts += m->getVertexCount();
                tris += m->getTriangleCount();
            }
            rTris += lc.roadTriangles;
            if (lc.waterObjId != 0) ++wChunks;
            inst += lc.instanceCount;
            if (lc.joltTerrainBody != 0xFFFFFFFFu) ++jBodies;
            if (lc.joltRoadBody != 0xFFFFFFFFu) ++jBodies;
        }
        stats.activeTerrainVertices = verts;
        stats.activeTerrainTriangles = tris;
        stats.activeRoadTriangles = rTris;
        stats.activeWaterChunks = wChunks;
        stats.activeInstances = inst;
        stats.activeJoltBodies = jBodies;
    }

    BiomeAtmosphere ProceduralWorldManager::sampleAtmosphereAt(const Vec3& pos) const noexcept
    {
        if (!noise || !roads) return BiomeAtmosphere{};
        const float h = roads->sampleFinalHeight(pos.x, pos.z);
        return NoiseField::blendAtmosphere(noise->sampleBiome(pos.x, pos.z, h));
    }

    void ProceduralWorldManager::collectChunkBorderLines(std::vector<Vec3>& outLinePairs) const
    {
        if (!config.showChunkBounds) return;
        const float cs = config.chunkSize;
        for (const auto& kv : loaded)
        {
            const LoadedChunk& lc = kv.second;
            const float x0 = lc.origin.x, z0 = lc.origin.z;
            const float x1 = x0 + cs, z1 = z0 + cs;
            const float y = std::max(config.waterLevel + 0.5f, lc.maxY + 0.8f);
            outLinePairs.push_back(Vec3(x0, y, z0)); outLinePairs.push_back(Vec3(x1, y, z0));
            outLinePairs.push_back(Vec3(x1, y, z0)); outLinePairs.push_back(Vec3(x1, y, z1));
            outLinePairs.push_back(Vec3(x1, y, z1)); outLinePairs.push_back(Vec3(x0, y, z1));
            outLinePairs.push_back(Vec3(x0, y, z1)); outLinePairs.push_back(Vec3(x0, y, z0));
        }
    }
}
