#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/GltfLoader.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace horizon;

namespace
{
    int gFailures = 0;

    void check(bool cond, const std::string& msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    bool nearf(float a, float b, float eps = 0.05f) noexcept
    {
        return std::fabs(a - b) <= eps;
    }

    void writeBinary(const fs::path& p, const std::vector<std::uint8_t>& bytes)
    {
        fs::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    void writeText(const fs::path& p, const std::string& s)
    {
        fs::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::out | std::ios::trunc);
        f << s;
    }

    // Minimal valid 2x2 RGBA PNG (pre-generated).
    std::vector<std::uint8_t> makeTinyPng()
    {
        return {
            0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
            0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x08,0x06,0x00,0x00,0x00,0x72,0xB6,0x0D,
            0x24,0x00,0x00,0x00,0x12,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xF0,
            0x1F,0x04,0x18,0x08,0xC0,0x00,0x00,0x27,0x7D,0x03,0xFD,0xB7,0xC7,0x12,0x2B,0x00,
            0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82
        };
    }

    std::vector<std::uint8_t> makeBoxTriBin()
    {
        // 3 vertices (pos + uv) + 3 uint16 indices = 64 bytes
        const float verts[9] = { 0,0,0,  1,0,0,  0,2,0 };
        const float uvs[6] = { 0,0, 1,0, 0,1 };
        const std::uint16_t idx[3] = { 0, 1, 2 };
        std::vector<std::uint8_t> buf(96, 0);
        std::memcpy(buf.data(), verts, sizeof(verts));
        std::memcpy(buf.data() + 36, uvs, sizeof(uvs));
        std::memcpy(buf.data() + 64, idx, sizeof(idx));
        return buf;
    }

    GameObject* spawnHierarchy(World& world, const GltfImportData& data, const std::string& label)
    {
        GameObject& root = world.createObject(world.generateUniqueName(label));
        std::vector<std::uint64_t> ids;
        ids.reserve(data.nodes.size());
        for (const auto& node : data.nodes)
        {
            GameObject& go = world.createObject(world.generateUniqueName(node.name));
            if (node.mesh)
            {
                go.setMesh(node.mesh);
                auto& dst = go.getMaterial();
                dst.color = node.material.baseColor;
                dst.alpha = node.material.alpha;
                dst.alphaMode = node.material.alphaMode;
                dst.alphaCutoff = node.material.alphaCutoff;
                dst.doubleSided = node.material.doubleSided;
                dst.transparent = (node.material.alphaMode == AlphaMode::Blend) || (node.material.alpha < 0.99f);
                dst.metallic = node.material.metallic;
                dst.roughness = node.material.roughness;
                dst.emissionEnabled = node.material.emissionEnabled;
                dst.emissiveColor = node.material.emissiveColor;
                dst.emissiveIntensity = node.material.emissiveIntensity;
                dst.occlusionStrength = node.material.occlusionStrength;
                dst.albedoMap = node.material.resolvedAlbedoKey;
                dst.normalMap = node.material.resolvedNormalKey;
                dst.metallicMap = node.material.resolvedMetallicKey;
                dst.roughnessMap = node.material.resolvedRoughnessKey;
                dst.emissiveMap = node.material.resolvedEmissiveKey;
                dst.occlusionMap = node.material.resolvedOcclusionKey;
            }
            go.getTransform().position = node.localPosition;
            go.getTransform().rotation = node.localRotationDeg;
            go.getTransform().scale = node.localScale;
            ids.push_back(go.getId());
        }
        for (std::size_t i = 0; i < data.nodes.size(); ++i)
        {
            const int p = data.nodes[i].parentNodeIndex;
            if (p >= 0 && static_cast<std::size_t>(p) < ids.size())
                world.reparentObject(ids[i], ids[static_cast<std::size_t>(p)]);
            else
                world.reparentObject(ids[i], root.getId());
        }
        return &root;
    }

    AABB hierarchyBounds(const World& world, const GameObject& root)
    {
        Vec3 bmin(1e30f, 1e30f, 1e30f), bmax(-1e30f, -1e30f, -1e30f);
        bool any = false;
        auto visit = [&](const GameObject& obj) {
            if (!obj.getMesh()) return;
            const auto& verts = obj.getMesh()->getVertexData();
            const Mat4 wm = world.getWorldModelMatrix(obj);
            for (const auto& v : verts)
            {
                Vec3 wp = wm.transformPoint(Vec3(v.px, v.py, v.pz));
                bmin.x = std::min(bmin.x, wp.x); bmin.y = std::min(bmin.y, wp.y); bmin.z = std::min(bmin.z, wp.z);
                bmax.x = std::max(bmax.x, wp.x); bmax.y = std::max(bmax.y, wp.y); bmax.z = std::max(bmax.z, wp.z);
                any = true;
            }
        };
        visit(root);
        for (const auto& obj : world.getObjects())
        {
            if (!obj || obj->getId() == root.getId()) continue;
            std::uint64_t p = obj->getParentId();
            while (p != 0)
            {
                if (p == root.getId()) { visit(*obj); break; }
                const GameObject* po = world.findObjectById(p);
                p = po ? po->getParentId() : 0;
            }
        }
        return any ? AABB(bmin, bmax) : AABB{};
    }
}

int main()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("horizon_v372_gltf_" + std::to_string(stamp));
    fs::create_directories(root);

    check(!std::string(kVersionString).empty(), "Version string is non-empty");

    const auto bin = makeBoxTriBin();
    writeBinary(root / "tri.bin", bin);
    writeBinary(root / "diff.png", makeTinyPng());

    // 1) Empty parent matrix node with 90-deg X rotation + non-uniform scale (0.01, 0.02, 0.03) + translation.
    {
        const fs::path p = root / "matrix_empty_parent.gltf";
        // Column-major matrix for T(5, 2, -3) * Rx(-90deg) * S(2, 3, 4)
        // Rx(-90): (x,y,z) -> (x, z, -y)
        // Col0 = (2, 0, 0, 0), Col1 = (0, 0, -3, 0), Col2 = (0, 4, 0, 0), Col3 = (5, 2, -3, 1)
        const std::string json = R"({
          "asset":{"version":"2.0"},
          "buffers":[{"uri":"tri.bin","byteLength":96}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":24,"target":34962},
            {"buffer":0,"byteOffset":64,"byteLength":6,"target":34963}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,2,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"}
          ],
          "meshes":[{"name":"Tri","primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2}]}],
          "nodes":[
            {"name":"EmptyParent","matrix":[2,0,0,0, 0,0,-3,0, 0,4,0,0, 5,2,-3,1],"children":[1]},
            {"name":"ChildMesh","mesh":0,"translation":[1,0,0]}
          ],
          "scenes":[{"nodes":[0]}],"scene":0
        })";
        writeText(p, json);

        GltfImportData data;
        std::string err;
        check(GltfLoader::loadScene(p.string(), data, &err), "1) Matrix empty parent glTF parses: " + err);
        check(data.nodes.size() == 2, "1) Empty parent preserved (2 nodes total)");
        check(!data.nodes[0].hasMesh() && data.nodes[1].hasMesh(), "1) Node 0 empty group, node 1 mesh");
        check(data.nodes[1].parentNodeIndex == 0, "1) Child points to empty parent node 0");

        World w;
        GameObject* rootGo = spawnHierarchy(w, data, "MatTest");
        const AABB hb = hierarchyBounds(w, *rootGo);
        const AABB cb = data.combinedMesh->getLocalBounds();
        check(nearf(hb.min.x, cb.min.x, 0.02f) && nearf(hb.min.y, cb.min.y, 0.02f) && nearf(hb.min.z, cb.min.z, 0.02f),
              "1) Hierarchy world min matches combinedMesh min");
        check(nearf(hb.max.x, cb.max.x, 0.02f) && nearf(hb.max.y, cb.max.y, 0.02f) && nearf(hb.max.z, cb.max.z, 0.02f),
              "1) Hierarchy world max matches combinedMesh max");
    }

    // 2) Negative scale reflection matrix.
    {
        const fs::path p = root / "neg_scale.gltf";
        const std::string json = R"({
          "asset":{"version":"2.0"},
          "buffers":[{"uri":"tri.bin","byteLength":96}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":64,"byteLength":6,"target":34963}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,2,0]},
            {"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
          ],
          "meshes":[{"name":"Tri","primitives":[{"attributes":{"POSITION":0},"indices":1}]}],
          "nodes":[{"name":"Mirrored","mesh":0,"matrix":[-2,0,0,0, 0,3,0,0, 0,0,1,0, 1,0,0,1]}],
          "scenes":[{"nodes":[0]}],"scene":0
        })";
        writeText(p, json);
        GltfImportData data;
        std::string err;
        check(GltfLoader::loadScene(p.string(), data, &err), "2) Negative scale matrix glTF parses");
        World w;
        GameObject* rootGo = spawnHierarchy(w, data, "Neg");
        const AABB hb = hierarchyBounds(w, *rootGo);
        const AABB cb = data.combinedMesh->getLocalBounds();
        check(nearf(hb.min.x, cb.min.x, 0.02f) && nearf(hb.max.x, cb.max.x, 0.02f) &&
              nearf(hb.min.y, cb.min.y, 0.02f) && nearf(hb.max.y, cb.max.y, 0.02f),
              "2) Negative scale reflection matches combinedMesh bounds");
    }

    // 3) KHR_materials_pbrSpecularGlossiness + alphaMode MASK + doubleSided + SceneSerializer round-trip.
    {
        const fs::path p = root / "spec_gloss_alpha.gltf";
        const std::string json = R"({
          "asset":{"version":"2.0"},
          "extensionsUsed":["KHR_materials_pbrSpecularGlossiness"],
          "buffers":[{"uri":"tri.bin","byteLength":96}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":24,"target":34962},
            {"buffer":0,"byteOffset":64,"byteLength":6,"target":34963}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,2,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"}
          ],
          "images":[{"uri":"diff.png","mimeType":"image/png"}],
          "textures":[{"source":0}],
          "materials":[{
            "name":"LeafSG",
            "alphaMode":"MASK",
            "alphaCutoff":0.35,
            "doubleSided":true,
            "extensions":{"KHR_materials_pbrSpecularGlossiness":{
              "diffuseFactor":[0.8,0.9,1.0,1.0],
              "diffuseTexture":{"index":0},
              "specularFactor":[0.2,0.2,0.2],
              "glossinessFactor":0.6
            }}
          }],
          "meshes":[{"name":"Card","primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2,"material":0}]}],
          "nodes":[{"name":"LeafNode","mesh":0}],
          "scenes":[{"nodes":[0]}],"scene":0
        })";
        writeText(p, json);

        AssetManager assets;
        assets.setProjectRoot(root);
        GltfImportData data;
        std::string err;
        check(assets.loadGltfScene(p.string(), data, &err), "3) SpecGloss + MASK glTF loads: " + err);
        check(data.nodes.size() == 1, "3) 1 node loaded");
        const auto& m = data.nodes[0].material;
        check(m.convertedFromSpecGloss, "3) Flagged as converted from SpecGloss");
        check(!m.resolvedAlbedoKey.empty(), "3) Diffuse texture mapped to resolvedAlbedoKey");
        check(m.alphaMode == AlphaMode::Mask, "3) alphaMode == MASK");
        check(nearf(m.alphaCutoff, 0.35f, 0.005f), "3) alphaCutoff == 0.35");
        check(m.doubleSided, "3) doubleSided == true");
        check(nearf(m.roughness, 0.4f, 0.005f), "3) roughness == 1 - glossiness (0.4)");
        check(!data.warnings.empty(), "3) Emits informative conversion warning");

        // Verify SceneSerializer preserves alphaMode, alphaCutoff, doubleSided, occlusionStrength, emissiveMap/occlusionMap.
        World w;
        GameObject& go = w.createObject("AlphaCard");
        go.setMesh(data.combinedMesh);
        go.getMaterial().alphaMode = AlphaMode::Mask;
        go.getMaterial().alphaCutoff = 0.35f;
        go.getMaterial().doubleSided = true;
        go.getMaterial().occlusionStrength = 0.65f;
        go.getMaterial().emissiveMap = "white";
        go.getMaterial().occlusionMap = "stone";
        const fs::path sceneFile = root / "alpha_roundtrip.hscene";
        check(SceneSerializer::save(w, sceneFile.string(), &err), "3) Scene save OK");
        World w2;
        check(SceneSerializer::load(sceneFile.string(), w2, &err, root, &assets), "3) Scene load OK");
        const GameObject* loadedGo = w2.findObjectByName("AlphaCard");
        check(loadedGo != nullptr, "3) AlphaCard reloaded");
        if (loadedGo)
        {
            const auto& lm = loadedGo->getMaterial();
            check(lm.alphaMode == AlphaMode::Mask, "3) Serialized alphaMode preserved");
            check(nearf(lm.alphaCutoff, 0.35f, 0.005f), "3) Serialized alphaCutoff preserved");
            check(lm.doubleSided, "3) Serialized doubleSided preserved");
            check(nearf(lm.occlusionStrength, 0.65f, 0.005f), "3) Serialized occlusionStrength preserved");
            check(lm.emissiveMap == "white" && lm.occlusionMap == "stone", "3) Serialized extra textures preserved");
        }
    }

    // 4) Multi-primitive node creates ONE transform parent + child primitive nodes (no double transform!).
    {
        const fs::path p = root / "multi_prim.gltf";
        const std::string json = R"({
          "asset":{"version":"2.0"},
          "buffers":[{"uri":"tri.bin","byteLength":96}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":64,"byteLength":6,"target":34963}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,2,0]},
            {"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
          ],
          "materials":[{"name":"M0"},{"name":"M1"}],
          "meshes":[{"name":"Split","primitives":[
            {"attributes":{"POSITION":0},"indices":1,"material":0},
            {"attributes":{"POSITION":0},"indices":1,"material":1}
          ]}],
          "nodes":[{"name":"Multi","mesh":0,"translation":[4,0,0],"scale":[2,2,2]}],
          "scenes":[{"nodes":[0]}],"scene":0
        })";
        writeText(p, json);
        GltfImportData data;
        std::string err;
        check(GltfLoader::loadScene(p.string(), data, &err), "4) Multi-prim glTF parses");
        check(data.nodes.size() == 3 && !data.nodes[0].hasMesh(), "4) 1 group parent + 2 primitive children");
        World w;
        GameObject* rootGo = spawnHierarchy(w, data, "Multi");
        const AABB hb = hierarchyBounds(w, *rootGo);
        const AABB cb = data.combinedMesh->getLocalBounds();
        check(nearf(hb.min.x, cb.min.x, 0.02f) && nearf(hb.max.x, cb.max.x, 0.02f) &&
              nearf(hb.max.y, cb.max.y, 0.02f),
              "4) Multi-primitive world bounds match combinedMesh (transform applied once)");
    }

    // 5) Real Game assets verification (all 16 GLB files if present in workspace!).
    fs::path gameAssets = fs::current_path() / "Game assets";
    if (!fs::is_directory(gameAssets)) gameAssets = fs::current_path() / ".." / ".." / "Game assets";
    if (fs::is_directory(gameAssets))
    {
        std::vector<fs::path> glbs;
        for (const auto& entry : fs::directory_iterator(gameAssets))
        {
            if (!entry.is_regular_file()) continue;
            std::string ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (ext == ".glb") glbs.push_back(entry.path());
        }
        std::sort(glbs.begin(), glbs.end());
        for (const auto& glb : glbs)
        {
            AssetManager am;
            GltfImportData d;
            std::string err;
            const bool ok = am.loadGltfScene(glb.string(), d, &err);
            check(ok, "5) Real GLB loads: " + glb.filename().string() + (ok ? "" : " (" + err + ")"));
            if (!ok) continue;

            World w;
            GameObject* rootGo = spawnHierarchy(w, d, glb.stem().string());
            const AABB hb = hierarchyBounds(w, *rootGo);
            const AABB cb = d.combinedMesh->getLocalBounds();
            const bool boundsMatch =
                nearf(hb.min.x, cb.min.x, 0.05f) && nearf(hb.min.y, cb.min.y, 0.05f) && nearf(hb.min.z, cb.min.z, 0.05f) &&
                nearf(hb.max.x, cb.max.x, 0.05f) && nearf(hb.max.y, cb.max.y, 0.05f) && nearf(hb.max.z, cb.max.z, 0.05f);
            const Vec3 hs = hb.max - hb.min;
            const Vec3 cs = cb.max - cb.min;
            check(boundsMatch, "5) Exact world bounds match for " + glb.filename().string() +
                " comb=(" + std::to_string(cs.x) + "," + std::to_string(cs.y) + "," + std::to_string(cs.z) + ")" +
                " hier=(" + std::to_string(hs.x) + "," + std::to_string(hs.y) + "," + std::to_string(hs.z) + ")");

            if (glb.filename() == "american_house.glb" || glb.filename() == "little_shop.glb")
            {
                std::size_t meshCount = 0, albedoCount = 0, withImgCount = 0;
                for (const auto& nd : d.nodes)
                {
                    if (!nd.hasMesh()) continue;
                    ++meshCount;
                    if (nd.material.baseColorImageIndex >= 0) ++withImgCount;
                    if (!nd.material.resolvedAlbedoKey.empty()) ++albedoCount;
                }
                check(albedoCount == withImgCount && withImgCount > 0,
                      "5) SpecGloss albedo restored for " + glb.filename().string() +
                      " (" + std::to_string(albedoCount) + "/" + std::to_string(withImgCount) +
                      " textured, " + std::to_string(meshCount) + " total meshes)");
            }
            if (glb.filename() == "pine_tree_01.glb")
            {
                const GltfNodeMesh* meshNode = nullptr;
                for (const auto& nd : d.nodes)
                {
                    if (nd.hasMesh()) { meshNode = &nd; break; }
                }
                check(meshNode != nullptr && meshNode->material.alphaMode == AlphaMode::Mask && meshNode->material.doubleSided,
                      "5) pine_tree_01.glb mesh node has alphaMode=MASK and doubleSided=true");
            }
        }
    }

    std::error_code ec;
    fs::remove_all(root, ec);

    if (gFailures == 0)
    {
        std::cout << "GltfV372Test PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "GltfV372Test FAILED (" << gFailures << " error(s))\n";
    return 1;
}
