#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Editor/EditorLayout.hpp"
#include "horizon/Editor/EditorPreferences.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/World.hpp"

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

    bool nearF(float a, float b, float eps = 1e-4f)
    {
        return std::fabs(a - b) <= eps;
    }
}

int main()
{
    using namespace horizon;

    // 1. Hierarchy parent-child operations & cycle prevention
    {
        World world;
        auto& rootA = world.createObject("RootA");
        auto& childB = world.createObject("ChildB");
        auto& grandC = world.createObject("GrandC");
        auto& other = world.createObject("Other");

        check(world.getRootObjects().size() == 4, "All 4 start as roots");
        check(!world.canReparent(rootA.getId(), rootA.getId()), "Self-parent rejected");
        check(!world.canReparent(rootA.getId(), 999999), "Dead/missing parent rejected");

        check(world.reparentObject(childB.getId(), rootA.getId()), "Reparent B under A");
        check(world.reparentObject(grandC.getId(), childB.getId()), "Reparent C under B");
        check(world.isDescendantOf(grandC.getId(), rootA.getId()), "C is descendant of A");
        check(world.isDescendantOf(childB.getId(), rootA.getId()), "B is descendant of A");
        check(!world.isDescendantOf(other.getId(), rootA.getId()), "Other not descendant of A");

        // Circular parenting prevention
        check(!world.canReparent(rootA.getId(), grandC.getId()), "Cycle A->C rejected");
        check(!world.reparentObject(rootA.getId(), childB.getId()), "Cycle A->B rejected");
        check(rootA.getParentId() == 0, "RootA stays root after cycle rejection");

        check(world.getRootObjects().size() == 2, "Roots should be A and Other");
        check(world.getChildren(rootA.getId()).size() == 1, "RootA has 1 direct child");
        check(world.getChildren(childB.getId()).size() == 1, "ChildB has 1 direct child");

        // World transform propagation
        rootA.getTransform().position = Vec3(10.0f, 0.0f, 0.0f);
        childB.getTransform().position = Vec3(0.0f, 3.0f, 0.0f);
        grandC.getTransform().position = Vec3(0.0f, 0.0f, 5.0f);
        const Vec3 wpC = world.getWorldPosition(grandC);
        check(nearF(wpC.x, 10.0f) && nearF(wpC.y, 3.0f) && nearF(wpC.z, 5.0f), "World position accumulates chain");

        // Unparenting to root
        check(world.reparentObject(grandC.getId(), 0), "Unparent C to root");
        check(grandC.getParentId() == 0, "C parentId is 0");
        check(world.getRootObjects().size() == 3, "Roots now A, C, Other");

        // Deleting parent unparents children safely
        check(world.removeObject(rootA.getId()), "Delete RootA");
        check(childB.getParentId() == 0, "ChildB safely unparented on parent deletion");
    }

    // 2. Undo/Redo of reparenting & rename
    {
        World world;
        EditorHistory history;
        auto& a = world.createObject("Alpha");
        auto& b = world.createObject("Beta");
        const std::uint64_t aId = a.getId();
        const std::uint64_t bId = b.getId();

        history.pushSnapshot(world, "Reparent");
        check(world.reparentObject(bId, aId), "Reparent Beta under Alpha");
        check(world.findObjectById(bId)->getParentId() == aId, "Parent set");

        check(history.undo(world), "Undo reparent");
        check(world.findObjectById(bId)->getParentId() == 0, "Undo restores root parent");

        check(history.redo(world), "Redo reparent");
        check(world.findObjectById(bId)->getParentId() == aId, "Redo restores parent");

        history.pushSnapshot(world, "Rename");
        world.findObjectById(aId)->setName("AlphaRenamed");
        check(history.undo(world), "Undo rename");
        check(world.findObjectById(aId)->getName() == "Alpha", "Undo restores original name");
    }

    // 3. Versioned EditorLayoutConfig persistence, clamping & corruption recovery
    {
        const auto tmpDir = std::filesystem::temp_directory_path() / "horizon_editor_layout_test";
        std::filesystem::create_directories(tmpDir);
        const auto iniPath = tmpDir / "editor_layout.ini";

        EditorLayoutConfig saved;
        saved.leftWidth = 310.0f;
        saved.rightWidth = 360.0f;
        saved.bottomHeight = 250.0f;
        saved.activeBottomTab = 2;
        saved.showBottomPanel = false;
        saved.snapEnabled = true;
        saved.gridSnap = 1.0f;
        saved.angleSnap = 30.0f;
        saved.scaleSnap = 0.25f;
        saved.assetBrowserGridView = false;
        saved.assetBrowserSortMode = 2;
        check(saved.saveToFile(iniPath), "Save versioned layout");

        EditorLayoutConfig loaded;
        check(loaded.loadFromFile(iniPath), "Load versioned layout");
        check(loaded.formatVersion == kEditorLayoutFormatVersion, "Layout format version preserved");
        check(nearF(loaded.leftWidth, 310.0f), "leftWidth preserved");
        check(nearF(loaded.rightWidth, 360.0f), "rightWidth preserved");
        check(nearF(loaded.bottomHeight, 250.0f), "bottomHeight preserved");
        check(loaded.activeBottomTab == 2, "activeBottomTab preserved");
        check(!loaded.showBottomPanel, "showBottomPanel preserved");
        check(loaded.snapEnabled && nearF(loaded.angleSnap, 30.0f), "snap settings preserved");
        check(!loaded.assetBrowserGridView && loaded.assetBrowserSortMode == 2, "asset browser prefs preserved");

        // Clamping on tiny window preserves minimum viewport space
        float lw = 0, rw = 0, bh = 0;
        saved.showBottomPanel = true;
        saved.clampToWindow(640.0f, 400.0f, lw, rw, bh);
        check(640.0f - lw - rw >= 279.0f, "Minimum viewport width preserved on small window");
        check(400.0f - 86.0f - bh >= 159.0f, "Minimum viewport height preserved on small window");

        // Corrupted file fallback
        const auto badPath = tmpDir / "corrupt.ini";
        { std::ofstream bf(badPath); bf << "GARBAGE %%% !!!\nleftWidth nan\n"; }
        EditorLayoutConfig fallback;
        fallback.leftWidth = 400.0f;
        fallback.loadFromFile(badPath);
        check(nearF(fallback.leftWidth, 270.0f), "NaN / garbage safely sanitized to default");

        // Legacy v0.32 unversioned file compatibility
        const auto legacyPath = tmpDir / "legacy.ini";
        { std::ofstream lf(legacyPath); lf << "leftWidth 295\nrightWidth 340\nbottomHeight 200\n"; }
        EditorLayoutConfig legacy;
        check(legacy.loadFromFile(legacyPath), "Legacy unversioned layout loads cleanly");
        check(nearF(legacy.leftWidth, 295.0f) && nearF(legacy.rightWidth, 340.0f), "Legacy dimensions loaded");

        std::filesystem::remove_all(tmpDir);
    }

    // 4. Scene serialization round-trip preserves parent-child hierarchy
    {
        const auto tmpScene = std::filesystem::temp_directory_path() / "horizon_v033_hierarchy.hscene";
        World src;
        auto& parent = src.createObject("RigRoot");
        parent.getTransform().position = Vec3(2.0f, 4.0f, -1.0f);
        auto& child = src.createObject("RigArm");
        child.getTransform().position = Vec3(1.5f, 0.0f, 0.0f);
        src.reparentObject(child.getId(), parent.getId());

        std::string err;
        check(SceneSerializer::save(src, tmpScene.string(), &err), "Save hierarchy scene");

        World dst;
        check(SceneSerializer::load(tmpScene.string(), dst, &err), "Load hierarchy scene");
        const GameObject* loadedChild = dst.findObjectByName("RigArm");
        const GameObject* loadedParent = dst.findObjectByName("RigRoot");
        check(loadedParent != nullptr && loadedChild != nullptr, "Parent and child restored");
        if (loadedParent && loadedChild)
        {
            check(loadedChild->getParentId() == loadedParent->getId(), "Parent ID relationship restored");
            const Vec3 wp = dst.getWorldPosition(*loadedChild);
            check(nearF(wp.x, 3.5f) && nearF(wp.y, 4.0f) && nearF(wp.z, -1.0f), "World matrix preserved after reload");
        }
        std::filesystem::remove(tmpScene);
    }

    // 5. v0.34.1: EditorPreferences persistence, recent projects, spaces in paths & corruption recovery
    {
        const auto tmpDir = std::filesystem::temp_directory_path() / "horizon_prefs_test_dir";
        std::filesystem::create_directories(tmpDir);
        const auto prefsPath = tmpDir / "preferences.ini";

        EditorPreferences prefs;
        prefs.showWelcomeOnStartup = false;
        prefs.defaultProjectDir = (tmpDir / "My Horizon Projects").string();
        prefs.addOrTouchRecentProject("Alpha Game", tmpDir / "My Horizon Projects" / "Alpha.hproj");
        prefs.addOrTouchRecentProject("Beta Game", tmpDir / "My Horizon Projects" / "Beta.hproj");
        // Re-adding Alpha moves it to index 0 without duplicating
        prefs.addOrTouchRecentProject("Alpha Game", tmpDir / "My Horizon Projects" / "Alpha.hproj");
        check(prefs.recentProjects.size() == 2, "Recent projects deduplicated");
        check(prefs.recentProjects[0].name == "Alpha Game", "Re-opened project promoted to top");
        check(!prefs.recentProjects[0].lastOpenedUtc.empty(), "Timestamp recorded");

        // Cap enforcement
        for (int i = 0; i < 15; ++i)
        {
            prefs.addOrTouchRecentProject("Proj" + std::to_string(i), tmpDir / ("p" + std::to_string(i) + ".hproj"));
        }
        check(prefs.recentProjects.size() == kMaxRecentProjects, "Recent projects capped at kMaxRecentProjects");

        std::string err;
        check(prefs.saveToFile(prefsPath, &err), "Save preferences atomically");

        EditorPreferences loaded;
        check(loaded.loadFromFile(prefsPath, &err), "Load preferences cleanly");
        check(!loaded.showWelcomeOnStartup, "showWelcomeOnStartup persisted");
        check(loaded.defaultProjectDir == prefs.defaultProjectDir, "Spaces in defaultProjectDir preserved");
        check(loaded.recentProjects.size() == kMaxRecentProjects, "Recent count preserved after reload");

        const std::string remTarget = loaded.recentProjects[0].hprojPath;
        loaded.removeRecentProject(remTarget);
        check(loaded.recentProjects.size() == kMaxRecentProjects - 1, "removeRecentProject removes entry");

        // Dynamic default directory must never be empty
        check(!EditorPreferences::computeDefaultProjectDir().empty(), "computeDefaultProjectDir returns non-empty path");

        // Corrupt file falls back cleanly to defaults
        const auto badPrefs = tmpDir / "bad_prefs.ini";
        { std::ofstream bf(badPrefs); bf << "NOT_HORIZON_PREFS 999\ngarbage\n"; }
        EditorPreferences recovered;
        recovered.showWelcomeOnStartup = false;
        check(!recovered.loadFromFile(badPrefs, &err), "Corrupt prefs reports failure");
        check(recovered.showWelcomeOnStartup, "Corrupt prefs safely resets to default true");

        std::filesystem::remove_all(tmpDir);
    }

    if (gFailures == 0)
    {
        std::cout << "EditorRefinementTest PASSED!\n";
        return 0;
    }
    return 1;
}
