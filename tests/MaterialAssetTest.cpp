#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Scene/MaterialAsset.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
    int gFailures = 0;

    void check(bool cond, const char* msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    bool near(float a, float b, float eps = 1e-4f)
    {
        return std::fabs(a - b) <= eps;
    }

    void writeText(const std::filesystem::path& p, const std::string& content)
    {
        std::filesystem::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::out | std::ios::trunc);
        f << content;
    }

    std::filesystem::path makeTempDir(const std::string& tag)
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto dir = std::filesystem::temp_directory_path() / ("horizon_mat_test_" + tag + "_" + std::to_string(stamp));
        std::filesystem::create_directories(dir);
        return dir;
    }
}

int main()
{
    using horizon::AssetRegistry;
    using horizon::MaterialAsset;

    const auto rootA = makeTempDir("a");
    const auto rootB = makeTempDir("b");

    // 1) Material creation, defaults, sanitization & round-trip serialization.
    {
        MaterialAsset brass;
        brass.name = "Brass";
        brass.id = AssetRegistry::generateGuid("brass");
        brass.baseColor = horizon::Vec3(0.77f, 0.61f, 0.31f);
        brass.metallic = 0.88f;
        brass.roughness = 0.28f;
        brass.ao = 0.95f;
        brass.alpha = 0.9f;
        brass.transparent = true;
        brass.emissionEnabled = true;
        brass.emissionColor = horizon::Vec3(0.95f, 0.62f, 0.20f);
        brass.emissionIntensity = 1.75f;
        brass.albedoMap = "assets/textures/brass_albedo.png";
        brass.normalMap = "assets/textures/brass_normal.png";
        brass.metallicMap = "assets/textures/brass_metal.png";
        brass.roughnessMap = "assets/textures/brass_rough.png";
        brass.uvScaleX = 2.0f;
        brass.uvScaleY = 3.0f;
        brass.uvOffsetX = 0.25f;
        brass.uvOffsetY = -0.5f;
        brass.filterMode = horizon::TextureFilterMode::Nearest;
        brass.wrapMode = horizon::TextureWrapMode::ClampToEdge;

        const auto matPath = rootA / "assets/materials/Brass.hmat";
        std::string err;
        check(brass.saveToFile(matPath, rootA, &err), "Save Brass.hmat");

        MaterialAsset loaded;
        check(loaded.loadFromFile(matPath, rootA, &err), "Load Brass.hmat");
        check(loaded.id == brass.id, "Preserves stable material ID");
        check(loaded.name == "Brass", "Preserves material name");
        check(near(loaded.baseColor.x, 0.77f) && near(loaded.baseColor.y, 0.61f) && near(loaded.baseColor.z, 0.31f), "Preserves baseColor");
        check(near(loaded.metallic, 0.88f), "Preserves metallic");
        check(near(loaded.roughness, 0.28f), "Preserves roughness");
        check(near(loaded.ao, 0.95f), "Preserves AO");
        check(near(loaded.alpha, 0.9f) && loaded.transparent, "Preserves alpha & transparent");
        check(loaded.emissionEnabled && near(loaded.emissionIntensity, 1.75f), "Preserves emission");
        check(loaded.albedoMap == "assets/textures/brass_albedo.png", "Preserves relative albedo map");
        check(loaded.normalMap == "assets/textures/brass_normal.png", "Preserves relative normal map");
        check(loaded.metallicMap == "assets/textures/brass_metal.png", "Preserves relative metallic map");
        check(loaded.roughnessMap == "assets/textures/brass_rough.png", "Preserves relative roughness map");
        check(near(loaded.uvScaleX, 2.0f) && near(loaded.uvScaleY, 3.0f), "Preserves UV scale");
        check(near(loaded.uvOffsetX, 0.25f) && near(loaded.uvOffsetY, -0.5f), "Preserves UV offset");
        check(loaded.filterMode == horizon::TextureFilterMode::Nearest, "Preserves filter mode");
        check(loaded.wrapMode == horizon::TextureWrapMode::ClampToEdge, "Preserves wrap mode");
        check(loaded.relativePath == "assets/materials/Brass.hmat", "Computes normalized relativePath");
    }

    // 2) Version validation, invalid rejection, forward-compatibility.
    {
        const auto badVer = rootA / "assets/materials/bad_ver.hmat";
        writeText(badVer, "HORIZON_MATERIAL 99\nNAME \"Future\"\nEND_MATERIAL\n");
        MaterialAsset m;
        std::string err;
        check(!m.loadFromFile(badVer, rootA, &err) && !err.empty(), "Rejects unsupported version 99");

        const auto badHdr = rootA / "assets/materials/bad_hdr.hmat";
        writeText(badHdr, "NOT_A_MATERIAL 1\nEND_MATERIAL\n");
        check(!m.loadFromFile(badHdr, rootA, &err), "Rejects invalid header");

        const auto truncated = rootA / "assets/materials/truncated.hmat";
        writeText(truncated, "HORIZON_MATERIAL 1\nNAME \"CutOff\"\nMETALLIC 0.5\n");
        check(!m.loadFromFile(truncated, rootA, &err), "Rejects truncated file missing END_MATERIAL");

        const auto fwd = rootA / "assets/materials/fwd.hmat";
        writeText(fwd, "HORIZON_MATERIAL 1\nNAME \"FwdMat\"\nUNKNOWN_FUTURE_FIELD 123 456\nMETALLIC 0.42\nEND_MATERIAL\n");
        check(m.loadFromFile(fwd, rootA, &err) && near(m.metallic, 0.42f), "Skips unknown future field safely");
    }

    // 3) Missing texture reference handling & absolute path normalization.
    {
        MaterialAsset m;
        m.name = "MissingTex";
        m.albedoMap = (rootA / "assets/textures/does_not_exist.png").string();
        const auto p = rootA / "assets/materials/MissingTex.hmat";
        std::string err;
        check(m.saveToFile(p, rootA, &err), "Saves material referencing missing texture");

        std::ifstream raw(p);
        std::string text((std::istreambuf_iterator<char>(raw)), std::istreambuf_iterator<char>());
        check(text.find("assets/textures/does_not_exist.png") != std::string::npos, "Writes relative texture path");
        check(text.find(rootA.string()) == std::string::npos, "No machine-specific absolute path written");
    }

    // 4) AssetManager CRUD, duplication, shared propagation, GLB sibling isolation.
    {
        horizon::AssetManager assets;
        assets.setProjectRoot(rootA);

        MaterialAsset init;
        init.name = "Copper";
        init.baseColor = horizon::Vec3(0.85f, 0.45f, 0.28f);
        init.metallic = 0.9f;
        init.roughness = 0.22f;
        std::string err;
        auto copper = assets.createMaterialAsset("assets/materials/Copper.hmat", init, &err);
        check(copper != nullptr, "AssetManager creates Copper.hmat");

        auto dup = assets.duplicateMaterialAsset("assets/materials/Copper.hmat", "assets/materials/CopperCopy.hmat", &err);
        check(dup != nullptr && dup->id != copper->id, "Duplicate generates fresh GUID");
        check(horizon::assetTypeFromExtension("assets/materials/Copper.hmat") == horizon::AssetType::Material, "AssetRegistry maps .hmat to Material");

        horizon::World world;
        auto& objA = world.createObject("ObjA");
        auto& objB = world.createObject("ObjB");
        auto& glbSibling = world.createObject("GlbSibling");
        copper->applyTo(objA.getMaterial(), copper->relativePath);
        copper->applyTo(objB.getMaterial(), copper->relativePath);
        glbSibling.getMaterial().color = horizon::Vec3(0.1f, 0.7f, 0.2f);
        glbSibling.getMaterial().albedoMap = "assets/imported/loco_img0.png";

        // Modify Copper.hmat and propagate live to all referencing objects!
        MaterialAsset edited = *copper;
        edited.baseColor = horizon::Vec3(0.95f, 0.80f, 0.30f);
        check(assets.saveMaterialAsset("assets/materials/Copper.hmat", edited, &err), "Save edited Copper.hmat");
        const std::size_t updated = assets.applyMaterialToWorld("assets/materials/Copper.hmat", world);
        check(updated == 2, "Propagates to exactly 2 referencing objects");
        check(near(objA.getMaterial().color.x, 0.95f) && near(objB.getMaterial().color.x, 0.95f), "Both shared objects updated live");
        check(near(glbSibling.getMaterial().color.y, 0.7f) && glbSibling.getMaterial().albedoMap == "assets/imported/loco_img0.png",
              "Does NOT overwrite sibling GLB sub-mesh material");

        // 5) Undo/Redo integration for material edits.
        horizon::EditorHistory history;
        history.pushSnapshot(world, "Edit Material Asset");
        edited.baseColor = horizon::Vec3(0.2f, 0.2f, 0.2f);
        assets.saveMaterialAsset("assets/materials/Copper.hmat", edited, &err);
        assets.applyMaterialToWorld("assets/materials/Copper.hmat", world);
        check(near(objA.getMaterial().color.x, 0.2f), "Edited value applied before undo");
        check(history.undo(world), "Undo succeeds");
        {
            auto* uA = world.findObjectByName("ObjA");
            auto* uB = world.findObjectByName("ObjB");
            check(uA && uB && near(uA->getMaterial().color.x, 0.95f) && near(uB->getMaterial().color.x, 0.95f),
                  "Undo restores previous material state");
        }
        check(history.redo(world), "Redo succeeds");
        {
            auto* rA = world.findObjectByName("ObjA");
            check(rA && near(rA->getMaterial().color.x, 0.2f), "Redo reapplies edited material state");
        }

        // Restore Copper to gold before scene save test.
        edited.baseColor = horizon::Vec3(0.95f, 0.80f, 0.30f);
        assets.saveMaterialAsset("assets/materials/Copper.hmat", edited, &err);
        assets.applyMaterialToWorld("assets/materials/Copper.hmat", world);

        // 6) Scene serialization round-trip with MAT_REF + project relocation!
        const auto sceneA = rootA / "scenes/mat_test.hscene";
        std::filesystem::create_directories(sceneA.parent_path());
        check(horizon::SceneSerializer::save(world, sceneA.string(), &err, rootA), "Save scene with MAT_REF");

        // Copy project folder from rootA -> rootB to simulate full project relocation!
        std::error_code ec;
        std::filesystem::copy(rootA, rootB, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
        check(!ec, "Relocate project directory A -> B");

        // Mutate relocated Copper.hmat so we verify scene load genuinely resolves the .hmat file!
        {
            MaterialAsset relMat;
            check(relMat.loadFromFile(rootB / "assets/materials/Copper.hmat", rootB, &err), "Load relocated Copper.hmat");
            relMat.baseColor = horizon::Vec3(0.60f, 0.35f, 0.85f);
            check(relMat.saveToFile(rootB / "assets/materials/Copper.hmat", rootB, &err), "Update relocated Copper.hmat");
        }

        horizon::AssetManager assetsB;
        assetsB.setProjectRoot(rootB);
        assetsB.importProjectAssets("assets");
        horizon::World loadedB;
        check(horizon::SceneSerializer::load((rootB / "scenes/mat_test.hscene").string(), loadedB, &err, rootB, &assetsB),
              "Load relocated scene with MAT_REF");
        auto* loadedObjA = loadedB.findObjectByName("ObjA");
        check(loadedObjA != nullptr, "ObjA exists after reload");
        if (loadedObjA)
        {
            check(loadedObjA->getMaterial().materialAssetPath == "assets/materials/Copper.hmat", "Preserves relative MAT_REF");
            check(near(loadedObjA->getMaterial().color.x, 0.60f) && near(loadedObjA->getMaterial().color.z, 0.85f),
                  "Reload resolves updated .hmat from relocated project");
        }

        // 7) Missing .hmat fallback preserves inline color without crashing!
        std::filesystem::remove(rootB / "assets/materials/Copper.hmat", ec);
        horizon::AssetManager assetsMissing;
        assetsMissing.setProjectRoot(rootB);
        horizon::World loadedFallback;
        check(horizon::SceneSerializer::load((rootB / "scenes/mat_test.hscene").string(), loadedFallback, &err, rootB, &assetsMissing),
              "Missing .hmat falls back gracefully without failing scene load");
        auto* fbObjA = loadedFallback.findObjectByName("ObjA");
        check(fbObjA != nullptr && near(fbObjA->getMaterial().color.x, 0.95f),
              "Missing .hmat uses inline fallback color saved in scene");
    }

    // Cleanup temp dirs.
    std::error_code ec;
    std::filesystem::remove_all(rootA, ec);
    std::filesystem::remove_all(rootB, ec);

    if (gFailures == 0)
    {
        std::cout << "MaterialAssetTest PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "MaterialAssetTest FAILED (" << gFailures << " error(s))\n";
    return 1;
}
