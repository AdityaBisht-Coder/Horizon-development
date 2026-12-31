#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Editor/EditorLayout.hpp"
#include "horizon/Project/Project.hpp"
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

    bool near(double a, double b, double eps = 1e-3)
    {
        return std::fabs(a - b) <= eps;
    }

    void writeText(const std::filesystem::path& p, const std::string& content)
    {
        std::filesystem::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::out | std::ios::trunc);
        f << content;
    }
}

int main()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() / ("horizon_v37_stab_" + std::to_string(stamp));
    std::filesystem::create_directories(root);

    // 1) Version consistency check.
    check(!std::string(horizon::kVersionString).empty(), "Version string is non-empty");

    // 2) Project creation validation + spaces in path + refuse overwrite.
    {
        horizon::ProjectConfig cfg;
        std::string err;
        check(!horizon::ProjectManager::createProject(root, "", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Rejects empty project name");
        check(!horizon::ProjectManager::createProject(root, "../escape", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Rejects path-traversal project name");
        check(!horizon::ProjectManager::createProject(root, "bad*name", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Rejects illegal Windows filename char");
        check(!horizon::ProjectManager::createProject(root, "traildot.", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Rejects trailing dot in project name");

        const auto spacedParent = root / "Folder With Spaces";
        check(horizon::ProjectManager::createProject(spacedParent, "My Test Project", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Creates project inside path containing spaces");
        check(!horizon::ProjectManager::createProject(spacedParent, "My Test Project", horizon::ProjectTemplate::Empty3D, cfg, &err),
              "Refuses silently overwriting existing project");

        // Atomic save + clamping extreme window sizes.
        cfg.windowWidth = 99999;
        cfg.windowHeight = 10;
        check(horizon::ProjectManager::save(cfg, &err), "Atomic project save succeeds");
        horizon::ProjectConfig loaded;
        check(horizon::ProjectManager::load(cfg.projectFile, loaded, &err), "Reloads saved project with spaces");
        check(loaded.windowWidth == 7680 && loaded.windowHeight == 240, "Clamps extreme window dimensions safely");
        check(loaded.engineVersion == horizon::kVersionString, "Records active engine version");
    }

    // 3) Malformed project rejection (missing END_PROJECT, escaping STARTUP_SCENE, malformed WINDOW).
    {
        horizon::ProjectConfig out;
        std::string err;
        const auto truncated = root / "truncated.hproj";
        writeText(truncated, "HORIZON_PROJECT 1\nNAME \"Cut\"\nSTARTUP_SCENE \"scenes/main.hscene\"\n");
        check(!horizon::ProjectManager::load(truncated, out, &err), "Rejects truncated .hproj missing END_PROJECT");

        const auto escaping = root / "escape.hproj";
        writeText(escaping, "HORIZON_PROJECT 1\nNAME \"Esc\"\nSTARTUP_SCENE \"../outside.hscene\"\nEND_PROJECT\n");
        check(!horizon::ProjectManager::load(escaping, out, &err), "Rejects escaping STARTUP_SCENE path");

        const auto badWin = root / "badwin.hproj";
        writeText(badWin, "HORIZON_PROJECT 1\nNAME \"BadW\"\nWINDOW notanumber 720\nEND_PROJECT\n");
        check(!horizon::ProjectManager::load(badWin, out, &err), "Rejects malformed WINDOW values");

        const auto missing = root / "does_not_exist.hproj";
        check(!horizon::ProjectManager::load(missing, out, &err), "Rejects non-existent .hproj cleanly");
    }

    // 4) Atomic EditorLayoutConfig save/load round-trip.
    {
        horizon::EditorLayoutConfig layout;
        layout.leftWidth = 305.0f;
        layout.activeBottomTab = 6;
        const auto lp = root / "layout.ini";
        std::string err;
        check(layout.saveToFile(lp, &err), "Atomic EditorLayoutConfig save succeeds");
        horizon::EditorLayoutConfig loaded;
        check(loaded.loadFromFile(lp, &err), "Reloads saved layout");
        check(near(loaded.leftWidth, 305.0, 0.5) && loaded.activeBottomTab == 6, "Preserves layout & Materials tab index 6");
    }

    // 5) AssetRegistry rejects duplicate GUIDs & duplicate paths.
    {
        const auto dupGuidReg = root / "dup_guid.hreg";
        writeText(dupGuidReg,
            "HORIZON_ASSET_REGISTRY 2\n"
            "COUNT 2\n"
            "ASSET \"sameguid\" \"assets/a.png\" texture 10 1 1 1\n"
            "ASSET \"sameguid\" \"assets/b.png\" texture 10 1 2 1\n"
            "END_REGISTRY\n");
        horizon::AssetRegistry reg;
        std::string err;
        check(!reg.load(dupGuidReg, &err) && err.find("Duplicate GUID") != std::string::npos,
              "AssetRegistry rejects duplicate GUIDs");

        const auto dupPathReg = root / "dup_path.hreg";
        writeText(dupPathReg,
            "HORIZON_ASSET_REGISTRY 2\n"
            "COUNT 2\n"
            "ASSET \"g1\" \"assets/a.png\" texture 10 1 1 1\n"
            "ASSET \"g2\" \"assets/a.png\" texture 10 1 2 1\n"
            "END_REGISTRY\n");
        check(!reg.load(dupPathReg, &err) && err.find("Duplicate relative path") != std::string::npos,
              "AssetRegistry rejects duplicate relative paths");
    }

    // 6) Profiler rejects sub-microsecond noise so Min never displays 0.00 ms.
    {
        horizon::Profiler prof;
        prof.recordFrame(0.0);
        prof.recordFrame(-0.01);
        prof.recordFrame(5e-7); // 0.0005 ms noise — must be rejected!
        check(prof.getSampleCount() == 0, "Profiler ignores sub-microsecond noise deltas");
        prof.recordFrame(0.0083);
        check(prof.getSampleCount() == 1 && near(prof.getMinFrameTimeMs(), 8.3, 0.05),
              "Profiler Min reflects real frame duration (> 0.00 ms)");
    }

    // 7) EditorHistory MaterialUndoPatch stays synchronized across mixed undo/redo sequences.
    {
        horizon::World world;
        auto& o = world.createObject("Cube");
        o.getTransform().position = horizon::Vec3(0.0f, 0.0f, 0.0f);

        horizon::EditorHistory hist;
        horizon::MaterialUndoPatch patch;
        patch.relativePath = "assets/materials/Brass.hmat";
        patch.beforeFileContents = "BEFORE_MAT";
        patch.afterFileContents = "TEMP_MAT";
        hist.pushMaterialSnapshot(world, "Edit Material Asset", patch);
        check(hist.updateLastMaterialPatchAfter("AFTER_MAT"), "Updates after-state for single drag transaction");

        // Interleave a non-material transform edit!
        hist.pushSnapshot(world, "Move Cube");
        o.getTransform().position = horizon::Vec3(5.0f, 0.0f, 0.0f);

        horizon::MaterialUndoPatch outPatch;
        check(hist.undo(world, &outPatch) && outPatch.relativePath.empty(),
              "Undo of non-material op emits empty material patch");
        check(hist.undo(world, &outPatch) && outPatch.relativePath == "assets/materials/Brass.hmat" &&
              outPatch.beforeFileContents == "BEFORE_MAT" && outPatch.afterFileContents == "AFTER_MAT",
              "Undo of material op emits exact synced before/after .hmat patch");

        horizon::MaterialUndoPatch redoPatch;
        check(hist.redo(world, &redoPatch) && redoPatch.afterFileContents == "AFTER_MAT",
              "Redo of material op emits exact synced after .hmat patch");
    }

    // 8) Legacy compatibility: HORIZON_SCENE 1 loads cleanly.
    {
        const auto v1Scene = root / "legacy_v1.hscene";
        writeText(v1Scene,
            "HORIZON_SCENE 1\n"
            "OBJECT_COUNT 1\n"
            "OBJECT 1 \"LegacyCube\"\n"
            "POSITION 1 2 3\n"
            "ROTATION 0 0 0\n"
            "SCALE 1 1 1\n"
            "COLOR 0.8 0.6 0.3\n"
            "MESH cube\n"
            "END_OBJECT\n"
            "END_SCENE\n");
        horizon::World legacyW;
        std::string err;
        check(horizon::SceneSerializer::load(v1Scene.string(), legacyW, &err), "Legacy HORIZON_SCENE 1 still loads");
        check(legacyW.findObjectByName("LegacyCube") != nullptr, "LegacyCube restored accurately");
    }

    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    if (gFailures == 0)
    {
        std::cout << "StabilityV37Test PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "StabilityV37Test FAILED (" << gFailures << " error(s))\n";
    return 1;
}
