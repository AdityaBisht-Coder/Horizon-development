#include "horizon/WorldGen/CityMapLoader.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/GltfLoader.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <unordered_set>

namespace horizon::worldgen
{
    namespace fs = std::filesystem;

    namespace
    {
        bool namesMatchCI(const std::string& a, const std::string& b) noexcept
        {
            if (b.empty() || a.size() < b.size()) return false;
            for (std::size_t i = 0; i + b.size() <= a.size(); ++i)
            {
                bool ok = true;
                for (std::size_t j = 0; j < b.size(); ++j)
                {
                    char ca = a[i + j];
                    char cb = b[j];
                    if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
                    if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
                    if (ca != cb) { ok = false; break; }
                }
                if (ok) return true;
            }
            return false;
        }
    }

    bool CityMapLoader::load(
        const MapDefinition& def,
        AssetManager& assets,
        World& world,
        ScriptEngine* scripts,
        std::string* outError
    )
    {
        const auto t0 = std::chrono::steady_clock::now();
        if (loaded) unload(assets, world, scripts);

        if (def.assetPath.empty())
        {
            if (outError) *outError = "Map '" + def.id + "' has an empty asset_path.";
            return false;
        }
        std::error_code ec;
        if (!fs::exists(def.assetPath, ec) || !fs::is_regular_file(def.assetPath, ec))
        {
            if (outError) *outError = "City map file not found: " + def.assetPath;
            return false;
        }

        // Load raw GLB via GltfLoader directly (never modifies original asset or pollutes project registry).
        GltfImportData data;
        std::string loadErr;
        if (!GltfLoader::loadScene(def.assetPath, data, &loadErr))
        {
            if (outError) *outError = "Failed to load city GLB '" + def.assetPath + "': " + loadErr;
            return false;
        }
        if (data.nodes.empty())
        {
            if (outError) *outError = "City GLB '" + def.assetPath + "' contains no nodes.";
            return false;
        }

        // Register any embedded/decoded textures cleanly under map-scoped keys so unload() releases them.
        const std::string texPrefix = "citymap_" + def.id + "_img_";
        std::vector<std::string> imgKeys(data.images.size());
        for (std::size_t i = 0; i < data.images.size(); ++i)
        {
            const auto& img = data.images[i];
            if (!img.decoded || !img.decoded->isValid()) continue;
            const std::string key = texPrefix + std::to_string(i);
            assets.registerTexture(key, img.decoded);
            registeredTextureKeys.push_back(key);
            imgKeys[i] = key;
        }

        // Parent root carries map placement transform (keeps original GLB geometry completely intact).
        const Mat4 rootMat = Mat4::fromTRS(def.worldOffset, def.worldRotationDeg, def.worldScale);
        GameObject& root = world.createObject("CityMap_" + def.id);
        root.getTransform().position = def.worldOffset;
        root.getTransform().rotation = def.worldRotationDeg;
        root.getTransform().scale = def.worldScale;
        rootObjectId = root.getId();
        createdObjectIds.push_back(rootObjectId);

        // Build per-node GameObjects preserving hierarchy, materials, UVs, normals, and double-sided flags.
        std::vector<std::uint64_t> nodeIds(data.nodes.size(), 0);
        std::vector<Mat4> nodeWorldMats(data.nodes.size(), rootMat);

        // Compute world matrices top-down (GltfLoader emits parents before children).
        for (std::size_t i = 0; i < data.nodes.size(); ++i)
        {
            const auto& gn = data.nodes[i];
            const Mat4 localM = Mat4::fromTRS(gn.localPosition, gn.localRotationDeg, gn.localScale);
            const Mat4 parentM = (gn.parentNodeIndex >= 0 && static_cast<std::size_t>(gn.parentNodeIndex) < i)
                ? nodeWorldMats[static_cast<std::size_t>(gn.parentNodeIndex)]
                : rootMat;
            nodeWorldMats[i] = Mat4::multiply(parentM, localM);

            if (!gn.hasMesh())
            {
                // Preserve empty transform parent nodes (e.g., Sketchfab Z-up -> Y-up rotation / FBX scale).
                GameObject& emptyObj = world.createObject("CityNode_" + std::to_string(i));
                emptyObj.setParentId((gn.parentNodeIndex >= 0 && nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)] != 0)
                                     ? nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)]
                                     : rootObjectId);
                emptyObj.getTransform().position = gn.localPosition;
                emptyObj.getTransform().rotation = gn.localRotationDeg;
                emptyObj.getTransform().scale = gn.localScale;
                nodeIds[i] = emptyObj.getId();
                createdObjectIds.push_back(emptyObj.getId());
                continue;
            }

            const std::string objName = "CityMesh_" + std::to_string(i);
            GameObject& obj = world.createObject(objName);
            obj.setParentId((gn.parentNodeIndex >= 0 && nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)] != 0)
                            ? nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)]
                            : rootObjectId);
            obj.getTransform().position = gn.localPosition;
            obj.getTransform().rotation = gn.localRotationDeg;
            obj.getTransform().scale = gn.localScale;
            obj.setMesh(gn.mesh);

            auto& m = obj.getMaterial();
            const auto& gm = gn.material;
            m.usePBR = true;
            m.color = gm.baseColor;
            m.alpha = gm.alpha;
            m.metallic = gm.metallic;
            m.roughness = std::clamp(gm.roughness, 0.08f, 1.0f);
            m.ao = 1.0f;
            m.emissiveColor = gm.emissiveColor;
            m.emissiveIntensity = gm.emissionEnabled ? gm.emissiveIntensity : 0.0f;
            m.emissionEnabled = gm.emissionEnabled;
            m.alphaMode = gm.alphaMode;
            m.alphaCutoff = gm.alphaCutoff;
            m.doubleSided = gm.doubleSided;
            m.transparent = (gm.alphaMode == AlphaMode::Blend || gm.alpha < 0.99f);
            m.occlusionStrength = gm.occlusionStrength;

            if (gm.baseColorImageIndex >= 0 && static_cast<std::size_t>(gm.baseColorImageIndex) < imgKeys.size())
                m.albedoMap = imgKeys[static_cast<std::size_t>(gm.baseColorImageIndex)];
            if (gm.normalImageIndex >= 0 && static_cast<std::size_t>(gm.normalImageIndex) < imgKeys.size())
                m.normalMap = imgKeys[static_cast<std::size_t>(gm.normalImageIndex)];
            if (gm.emissiveImageIndex >= 0 && static_cast<std::size_t>(gm.emissiveImageIndex) < imgKeys.size())
                m.emissiveMap = imgKeys[static_cast<std::size_t>(gm.emissiveImageIndex)];
            if (gm.occlusionImageIndex >= 0 && static_cast<std::size_t>(gm.occlusionImageIndex) < imgKeys.size())
                m.occlusionMap = imgKeys[static_cast<std::size_t>(gm.occlusionImageIndex)];

            nodeIds[i] = obj.getId();
            createdObjectIds.push_back(obj.getId());
        }

        // Compute transformed world bounds & build lightweight Jolt collision + camera ground grid.
        Vec3 bMin(1e9f, 1e9f, 1e9f), bMax(-1e9f, -1e9f, -1e9f);
        std::size_t meshCount = 0, vertCount = 0, triCount = 0;
        std::unordered_set<std::string> uniqueMats;
        std::vector<Vec3> roadColTris;
        std::vector<Vec3> solidColTris;

        for (std::size_t i = 0; i < data.nodes.size(); ++i)
        {
            const auto& gn = data.nodes[i];
            if (!gn.hasMesh())
            {
                // Preserve empty transform parent nodes (e.g., Sketchfab Z-up -> Y-up rotation / FBX scale).
                GameObject& emptyObj = world.createObject("CityNode_" + std::to_string(i));
                emptyObj.setParentId((gn.parentNodeIndex >= 0 && nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)] != 0)
                                     ? nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)]
                                     : rootObjectId);
                emptyObj.getTransform().position = gn.localPosition;
                emptyObj.getTransform().rotation = gn.localRotationDeg;
                emptyObj.getTransform().scale = gn.localScale;
                nodeIds[i] = emptyObj.getId();
                createdObjectIds.push_back(emptyObj.getId());
                continue;
            }
            ++meshCount;
            uniqueMats.insert(gn.material.name);
            const auto& verts = gn.mesh->getVertexData();
            vertCount += verts.size();
            triCount += verts.size() / 3;

            const bool skipCollider = (!def.skipMaterialName.empty() && namesMatchCI(gn.material.name, def.skipMaterialName));
            const Mat4& wm = nodeWorldMats[i];

            for (std::size_t v = 0; v + 2 < verts.size(); v += 3)
            {
                const Vec3 a = wm.transformPoint(Vec3(verts[v + 0].px, verts[v + 0].py, verts[v + 0].pz));
                const Vec3 b = wm.transformPoint(Vec3(verts[v + 1].px, verts[v + 1].py, verts[v + 1].pz));
                const Vec3 c = wm.transformPoint(Vec3(verts[v + 2].px, verts[v + 2].py, verts[v + 2].pz));

                bMin.x = std::min({ bMin.x, a.x, b.x, c.x });
                bMin.y = std::min({ bMin.y, a.y, b.y, c.y });
                bMin.z = std::min({ bMin.z, a.z, b.z, c.z });
                bMax.x = std::max({ bMax.x, a.x, b.x, c.x });
                bMax.y = std::max({ bMax.y, a.y, b.y, c.y });
                bMax.z = std::max({ bMax.z, a.z, b.z, c.z });

                if (skipCollider || def.colliderMode == MapColliderMode::Procedural) continue;

                const Vec3 cr = (b - a).cross(c - a);
                const float lenSq = cr.lengthSquared();
                if (lenSq < 1e-8f) continue;
                const float ny = std::fabs(cr.y) / std::sqrt(lenSq);

                if (ny >= 0.72f)
                {
                    roadColTris.push_back(a);
                    roadColTris.push_back(b);
                    roadColTris.push_back(c);
                }
                else if (scripts && def.colliderMode != MapColliderMode::RoadAndGround)
                {
                    solidColTris.push_back(a);
                    solidColTris.push_back(b);
                    solidColTris.push_back(c);
                }
            }
        }

        // Populate lightweight ground-height spatial lookup for Chase/Free cameras.
        fallbackGroundY = def.spawnPosition.y - 0.30f;
        if (bMax.x > bMin.x + 1.0f && bMax.z > bMin.z + 1.0f)
        {
            groundGridBounds = AABB{ bMin, bMax };
            groundHeightGrid.assign(static_cast<std::size_t>(kGroundGridRes * kGroundGridRes), fallbackGroundY);
            const float spanX = std::max(1.0f, bMax.x - bMin.x);
            const float spanZ = std::max(1.0f, bMax.z - bMin.z);
            for (std::size_t t = 0; t + 2 < roadColTris.size(); t += 3)
            {
                const Vec3& a = roadColTris[t];
                const Vec3& b = roadColTris[t + 1];
                const Vec3& c = roadColTris[t + 2];
                const float cy = (a.y + b.y + c.y) / 3.0f;
                // Ignore skyscraper rooftops when building drivable street ground height grid
                if (cy > fallbackGroundY + 12.0f) continue;
                const float cx = (a.x + b.x + c.x) / 3.0f;
                const float cz = (a.z + b.z + c.z) / 3.0f;
                const int gx = std::clamp(static_cast<int>(((cx - bMin.x) / spanX) * kGroundGridRes), 0, kGroundGridRes - 1);
                const int gz = std::clamp(static_cast<int>(((cz - bMin.z) / spanZ) * kGroundGridRes), 0, kGroundGridRes - 1);
                float& cell = groundHeightGrid[static_cast<std::size_t>(gz * kGroundGridRes + gx)];
                if (cell == fallbackGroundY || cy > cell) cell = cy;
            }
            hasGroundGrid = true;
        }

        // Submit 2 combined static Jolt MeshShapes (roads/ground = DryAsphalt, buildings/walls = Gravel)
        // for fast broad-phase performance and crisp vehicle surface telemetry!
        if (scripts)
        {
            if (def.colliderMode == MapColliderMode::PerMeshSolid)
            {
                for (std::size_t i = 0; i < data.nodes.size(); ++i)
                {
                    const auto& gn = data.nodes[i];
                    if (!gn.hasMesh())
            {
                // Preserve empty transform parent nodes (e.g., Sketchfab Z-up -> Y-up rotation / FBX scale).
                GameObject& emptyObj = world.createObject("CityNode_" + std::to_string(i));
                emptyObj.setParentId((gn.parentNodeIndex >= 0 && nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)] != 0)
                                     ? nodeIds[static_cast<std::size_t>(gn.parentNodeIndex)]
                                     : rootObjectId);
                emptyObj.getTransform().position = gn.localPosition;
                emptyObj.getTransform().rotation = gn.localRotationDeg;
                emptyObj.getTransform().scale = gn.localScale;
                nodeIds[i] = emptyObj.getId();
                createdObjectIds.push_back(emptyObj.getId());
                continue;
            }
                    if (!def.skipMaterialName.empty() && namesMatchCI(gn.material.name, def.skipMaterialName)) continue;
                    const auto& verts = gn.mesh->getVertexData();
                    const Mat4& wm = nodeWorldMats[i];
                    std::vector<Vec3> tris;
                    tris.reserve(verts.size());
                    for (const auto& v : verts) tris.push_back(wm.transformPoint(Vec3(v.px, v.py, v.pz)));
                    const std::uint32_t bid = scripts->addJoltStaticMesh(tris, def.defaultSurface, nodeIds[i]);
                    if (bid != 0xFFFFFFFFu) joltBodyIds.push_back(bid);
                }
            }
            else
            {
                if (!roadColTris.empty())
                {
                    const std::uint32_t bid = scripts->addJoltStaticMesh(roadColTris, def.defaultSurface, rootObjectId);
                    if (bid != 0xFFFFFFFFu) joltBodyIds.push_back(bid);
                }
                if (!solidColTris.empty())
                {
                    const std::uint32_t bid = scripts->addJoltStaticMesh(solidColTris, SurfaceMaterialType::Gravel, rootObjectId);
                    if (bid != 0xFFFFFFFFu) joltBodyIds.push_back(bid);
                }
            }
            scripts->optimizeJoltBroadPhase();
        }

        const auto t1 = std::chrono::steady_clock::now();
        stats = CityMapStats{};
        stats.mapId = def.id;
        stats.assetPath = def.assetPath;
        stats.loadMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        stats.meshCount = meshCount;
        stats.materialCount = uniqueMats.size();
        stats.textureCount = registeredTextureKeys.size();
        stats.vertexCount = vertCount;
        stats.triangleCount = triCount;
        stats.roadCollisionTris = roadColTris.size() / 3;
        stats.solidCollisionTris = solidColTris.size() / 3;
        stats.joltBodyCount = joltBodyIds.size();
        stats.worldBounds = AABB{ bMin, bMax };
        loaded = true;
        return true;
    }

    void CityMapLoader::unload(AssetManager& assets, World& world, ScriptEngine* scripts)
    {
        const auto t0 = std::chrono::steady_clock::now();
        if (scripts)
        {
            for (std::uint32_t bid : joltBodyIds)
                scripts->removeJoltBody(bid);
            if (!joltBodyIds.empty())
                scripts->optimizeJoltBroadPhase();
        }
        joltBodyIds.clear();

        // Remove children in reverse creation order before root object.
        for (auto it = createdObjectIds.rbegin(); it != createdObjectIds.rend(); ++it)
            world.removeObject(*it);
        createdObjectIds.clear();
        rootObjectId = 0;

        for (const auto& key : registeredTextureKeys)
            assets.removeTexture(key);
        registeredTextureKeys.clear();

        groundHeightGrid.clear();
        hasGroundGrid = false;
        loaded = false;
        const auto t1 = std::chrono::steady_clock::now();
        stats.lastUnloadMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        stats.joltBodyCount = 0;
        stats.meshCount = 0;
        stats.triangleCount = 0;
        stats.mapId.clear();
    }

    float CityMapLoader::sampleGroundHeight(float wx, float wz) const noexcept
    {
        if (!hasGroundGrid || groundHeightGrid.empty()) return fallbackGroundY;
        const float spanX = std::max(1.0f, groundGridBounds.max.x - groundGridBounds.min.x);
        const float spanZ = std::max(1.0f, groundGridBounds.max.z - groundGridBounds.min.z);
        const int gx = std::clamp(static_cast<int>(((wx - groundGridBounds.min.x) / spanX) * kGroundGridRes), 0, kGroundGridRes - 1);
        const int gz = std::clamp(static_cast<int>(((wz - groundGridBounds.min.z) / spanZ) * kGroundGridRes), 0, kGroundGridRes - 1);
        return groundHeightGrid[static_cast<std::size_t>(gz * kGroundGridRes + gx)];
    }
}
