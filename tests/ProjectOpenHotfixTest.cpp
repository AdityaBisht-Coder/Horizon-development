#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Project/Project.hpp"
#include "horizon/Scene/MaterialAsset.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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

    void writeText(const std::filesystem::path& p, const std::string& content)
    {
        std::filesystem::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::out | std::ios::trunc);
        f << content;
    }

    std::string readBytes(const std::filesystem::path& p)
    {
        std::ifstream f(p, std::ios::in | std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }

    bool hasTempRegistryFiles(const std::filesystem::path& dir, const std::string& prefix)
    {
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) return false;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
        {
            const std::string name = entry.path().filename().string();
            if (name.find(prefix + ".tmp") == 0)
            {
                return true;
            }
        }
        return false;
    }

#ifdef _WIN32
    class ScopedExclusiveLock
    {
    public:
        explicit ScopedExclusiveLock(const std::filesystem::path& path, DWORD shareMode = 0)
        {
            m_handle = CreateFileW(
                path.c_str(),
                GENERIC_READ,
                shareMode, // Omitting FILE_SHARE_DELETE/WRITE prevents MoveFileExW from replacing the file.
                nullptr,
                OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL,
                nullptr
            );
        }

        ~ScopedExclusiveLock()
        {
            if (m_handle != INVALID_HANDLE_VALUE)
            {
                CloseHandle(m_handle);
            }
        }

        ScopedExclusiveLock(const ScopedExclusiveLock&) = delete;
        ScopedExclusiveLock& operator=(const ScopedExclusiveLock&) = delete;

        bool isLocked() const { return m_handle != INVALID_HANDLE_VALUE; }

    private:
        HANDLE m_handle = INVALID_HANDLE_VALUE;
    };
#endif
}

int main()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() / ("horizon_v371_open_hotfix_" + std::to_string(stamp));
    std::filesystem::create_directories(root);

    check(!std::string(horizon::kVersionString).empty(), "Version string is non-empty");

    horizon::ProjectConfig projA;
    horizon::ProjectConfig projB;
    std::string err;

    check(horizon::ProjectManager::createProject(root, "ProjectA", horizon::ProjectTemplate::Empty3D, projA, &err),
          "Create valid ProjectA");
    check(horizon::ProjectManager::createProject(root, "ProjectB", horizon::ProjectTemplate::Empty3D, projB, &err),
          "Create valid ProjectB");

    // Add a distinctive .hmat asset inside ProjectA to verify cache isolation.
    {
        horizon::MaterialAsset matA;
        matA.name = "OnlyInProjectA";
        matA.id = "mat-a-001";
        check(matA.saveToFile(projA.projectRoot / "assets/materials/OnlyInProjectA.hmat", projA.projectRoot, &err),
              "Write OnlyInProjectA.hmat");
    }

    // 1) Valid project + valid startup scene succeeds.
    horizon::ProjectConfig activeCfg;
    horizon::AssetManager activeAssets;
    horizon::World activeWorld;
    check(horizon::ProjectManager::openProjectTransactional(projA.projectFile, activeCfg, activeAssets, activeWorld, &err),
          "1) Valid project + valid startup scene returns true");
    check(err.empty(), "1) Error message cleared on success");
    check(activeCfg.name == "ProjectA", "1) Active config matches ProjectA");
    check(activeWorld.findObjectByName("BrassCube") != nullptr, "1) ProjectA scene objects loaded");
    check(activeAssets.getMaterialAsset("assets/materials/OnlyInProjectA.hmat") != nullptr,
          "1) ProjectA .hmat material loaded");

    // 2) Valid project + missing startup scene returns false & preserves ProjectA intact!
    horizon::ProjectConfig missingSceneProj;
    check(horizon::ProjectManager::createProject(root, "MissingSceneProj", horizon::ProjectTemplate::Empty3D, missingSceneProj, &err),
          "Create MissingSceneProj");
    std::error_code ec;
    std::filesystem::remove(missingSceneProj.projectRoot / missingSceneProj.startupScene, ec);

    // Put a distinctive marker object in activeWorld to confirm zero demo fallback & zero wipe.
    activeWorld.createObject("ProjectAMarker");
    const std::size_t expectedCountA = activeWorld.getObjectCount();

    check(!horizon::ProjectManager::openProjectTransactional(missingSceneProj.projectFile, activeCfg, activeAssets, activeWorld, &err),
          "2) Missing startup scene returns false");
    check(!err.empty() && err.find("startup scene") != std::string::npos,
          "2) Preserves descriptive startup-scene failure error");
    check(activeCfg.name == "ProjectA", "2) Active project config remains ProjectA (atomic rollback)");
    check(activeWorld.findObjectByName("ProjectAMarker") != nullptr && activeWorld.getObjectCount() == expectedCountA,
          "2) Active world remains ProjectA (no demo fallback, no mixed data)");
    check(activeAssets.getMaterialAsset("assets/materials/OnlyInProjectA.hmat") != nullptr,
          "2) Active asset cache remains ProjectA");

    // 3) Valid project + corrupted startup scene returns false & preserves ProjectA intact!
    horizon::ProjectConfig corruptSceneProj;
    check(horizon::ProjectManager::createProject(root, "CorruptSceneProj", horizon::ProjectTemplate::Empty3D, corruptSceneProj, &err),
          "Create CorruptSceneProj");
    writeText(corruptSceneProj.projectRoot / corruptSceneProj.startupScene, "CORRUPTED_GARBAGE_NOT_A_SCENE\n");

    check(!horizon::ProjectManager::openProjectTransactional(corruptSceneProj.projectFile, activeCfg, activeAssets, activeWorld, &err),
          "3) Corrupted startup scene returns false");
    check(!err.empty() && err.find("startup scene") != std::string::npos,
          "3) Preserves descriptive error for corrupted startup scene");
    check(activeCfg.name == "ProjectA", "3) Active project remains ProjectA after corrupted scene switch");
    check(activeWorld.findObjectByName("ProjectAMarker") != nullptr,
          "3) ProjectA world untouched (no demo fallback)");
    check(activeWorld.findObjectByName("Coin_1") == nullptr,
          "3) Demo scene objects never leaked into world");

    // 4) Invalid .hproj returns false & preserves ProjectA.
    const auto badHproj = root / "bad.hproj";
    writeText(badHproj, "NOT_A_PROJECT 99\n");
    check(!horizon::ProjectManager::openProjectTransactional(badHproj, activeCfg, activeAssets, activeWorld, &err),
          "4) Invalid .hproj returns false");
    check(!err.empty(), "4) Preserves error message for invalid .hproj");
    check(activeCfg.name == "ProjectA" && activeWorld.findObjectByName("ProjectAMarker") != nullptr,
          "4) ProjectA remains completely intact after invalid .hproj");

    // 5) Opening missing-scene project from completely fresh empty state produces NO demo fallback.
    {
        horizon::ProjectConfig emptyCfg;
        horizon::AssetManager emptyAssets;
        horizon::World emptyWorld;
        std::string emptyErr;
        check(!horizon::ProjectManager::openProjectTransactional(missingSceneProj.projectFile, emptyCfg, emptyAssets, emptyWorld, &emptyErr),
              "5) Fresh open of missing-scene project returns false");
        check(!emptyErr.empty(), "5) Descriptive error retained on fresh failed open");
        check(emptyWorld.getObjectCount() == 0, "5) No demo scene fallback on fresh failed open");
    }

    // 6) Successful switch from ProjectA -> ProjectB replaces ALL state cleanly (no stale ProjectA data!).
    check(horizon::ProjectManager::openProjectTransactional(projB.projectFile, activeCfg, activeAssets, activeWorld, &err),
          "6) Successful switch ProjectA -> ProjectB returns true");
    check(err.empty(), "6) Error message cleared after successful switch");
    check(activeCfg.name == "ProjectB", "6) Active project switched to ProjectB");
    check(activeWorld.findObjectByName("ProjectAMarker") == nullptr, "6) No stale ProjectA world objects");
    check(activeAssets.getMaterialAsset("assets/materials/OnlyInProjectA.hmat") == nullptr,
          "6) No stale ProjectA material assets");

    // 7) Verify compatibility with a v0.37.0 .hproj file.
    {
        const auto v370Dir = root / "LegacyV370";
        const auto v370Hproj = v370Dir / "LegacyV370.hproj";
        writeText(v370Hproj,
            "HORIZON_PROJECT 1\n"
            "NAME \"LegacyV370\"\n"
            "VERSION \"1.0.0\"\n"
            "ENGINE_VERSION \"0.37.0\"\n"
            "STARTUP_SCENE \"scenes/main.hscene\"\n"
            "ASSETS_DIR \"assets\"\n"
            "SCENES_DIR \"scenes\"\n"
            "SCRIPTS_DIR \"scripts\"\n"
            "ASSET_REGISTRY \"asset_registry.hreg\"\n"
            "SCRIPT_ASSEMBLY \"\"\n"
            "WINDOW 1280 720\n"
            "QUALITY medium\n"
            "END_PROJECT\n");
        writeText(v370Dir / "scenes/main.hscene",
            "HORIZON_SCENE 2\n"
            "AMBIENT 0.4 0.4 0.4 0.3\n"
            "OBJECT_COUNT 1\n"
            "OBJECT 1 \"V370Cube\"\n"
            "POSITION 0 0 0\n"
            "ROTATION 0 0 0\n"
            "SCALE 1 1 1\n"
            "COLOR 0.77 0.61 0.31\n"
            "MESH cube\n"
            "END_OBJECT\n"
            "END_SCENE\n");
        horizon::ProjectConfig lCfg;
        horizon::AssetManager lAssets;
        horizon::World lWorld;
        std::string lErr;
        check(horizon::ProjectManager::openProjectTransactional(v370Hproj, lCfg, lAssets, lWorld, &lErr),
              "7) Opens v0.37.0 project seamlessly");
        check(lWorld.findObjectByName("V370Cube") != nullptr, "7) Restores V370Cube accurately");
    }

    // 8) Direct AssetRegistry::save() failure against a directory target cleans up temp files.
    {
        const auto dirTarget = root / "registry_is_dir";
        std::filesystem::create_directories(dirTarget);
        horizon::AssetRegistry reg;
        std::string regErr;
        check(!reg.save(dirTarget, &regErr), "8) AssetRegistry::save() fails when target is a directory");
        check(!regErr.empty(), "8) AssetRegistry::save() populates error message for directory target");
        check(!hasTempRegistryFiles(root, "registry_is_dir"),
              "8) AssetRegistry::save() removes temp file after replacement failure");
        check(std::filesystem::is_directory(dirTarget, ec),
              "8) Existing directory target preserved intact");
    }

    // 9) ProjectManager::openProjectTransactional() fails cleanly and preserves active project
    //    when ASSET_REGISTRY points to an unwritable target directory.
    {
        horizon::ProjectConfig regFailProj;
        check(horizon::ProjectManager::createProject(root, "RegDirFailProj", horizon::ProjectTemplate::Empty3D, regFailProj, &err),
              "Create RegDirFailProj");
        const auto regDirPath = regFailProj.projectRoot / "reg_dir_target";
        std::filesystem::create_directories(regDirPath);
        regFailProj.assetRegistryFile = "reg_dir_target";
        check(horizon::ProjectManager::save(regFailProj, &err), "Save RegDirFailProj with directory registry");

        activeWorld.createObject("ProjectBMarker");
        const std::size_t expectedCountB = activeWorld.getObjectCount();

        check(!horizon::ProjectManager::openProjectTransactional(regFailProj.projectFile, activeCfg, activeAssets, activeWorld, &err),
              "9) openProjectTransactional() returns false when registry save fails");
        check(!err.empty() && err.find("asset registry") != std::string::npos,
              "9) Error message identifies asset registry persistence failure");
        check(activeCfg.name == "ProjectB", "9) Active config remains ProjectB after registry save failure");
        check(activeWorld.findObjectByName("ProjectBMarker") != nullptr && activeWorld.getObjectCount() == expectedCountB,
              "9) Active world remains ProjectB after registry save failure");
        check(!hasTempRegistryFiles(regFailProj.projectRoot, "reg_dir_target"),
              "9) No leftover temp registry file after failed project open");
    }

#ifdef _WIN32
    // 10) Windows exclusive file lock: AssetRegistry::save() never deletes/corrupts existing registry.
    {
        const auto lockedDir = root / "locked_registry_test";
        std::filesystem::create_directories(lockedDir);
        const auto regPath = lockedDir / "asset_registry.hreg";
        const auto assetPath = lockedDir / "assets/textures/sample.png";
        writeText(assetPath, "initial-asset-bytes");

        horizon::AssetRegistry originalReg;
        originalReg.scanDirectory(lockedDir, "assets");
        std::string regErr;
        check(originalReg.save(regPath, &regErr), "10) Initial registry save succeeds");
        const std::string originalBytes = readBytes(regPath);
        check(!originalBytes.empty(), "10) Initial registry file is non-empty");

        // Modify in-memory registry by adding another file, then lock the on-disk registry exclusively.
        writeText(lockedDir / "assets/textures/second.png", "second-asset-bytes");
        horizon::AssetRegistry updatedReg;
        updatedReg.scanDirectory(lockedDir, "assets");

        {
            ScopedExclusiveLock lock(regPath);
            check(lock.isLocked(), "10) Acquired exclusive Win32 lock on existing registry");
            check(!updatedReg.save(regPath, &regErr),
                  "10) AssetRegistry::save() returns false when existing registry is locked");
            check(!regErr.empty(), "10) AssetRegistry::save() provides error details on locked target");
            check(!hasTempRegistryFiles(lockedDir, "asset_registry.hreg"),
                  "10) Temp file cleaned up after locked replacement failure");
        }

        const std::string preservedBytes = readBytes(regPath);
        check(preservedBytes == originalBytes,
              "10) Existing registry bytes preserved identically after failed replacement");

        check(updatedReg.save(regPath, &regErr), "10) Registry save succeeds once lock is released");
        check(regErr.empty(), "10) Error cleared after successful unlocked save");
    }

    // 11) Windows exclusive lock during openProjectTransactional() fails transaction,
    //     preserves active ProjectB state, and preserves target project's existing registry.
    {
        horizon::ProjectConfig lockedProj;
        check(horizon::ProjectManager::createProject(root, "LockedRegProj", horizon::ProjectTemplate::Empty3D, lockedProj, &err),
              "Create LockedRegProj");
        const auto targetRegPath = horizon::ProjectManager::getAssetRegistryPath(lockedProj);
        const std::string targetOriginalBytes = readBytes(targetRegPath);
        check(!targetOriginalBytes.empty(), "11) LockedRegProj has initial persisted registry");

        // Add an asset so the transaction also refreshes registry content before attempting save.
        writeText(lockedProj.projectRoot / "assets/textures/added.png", "new-bytes");

        const std::size_t expectedCountB = activeWorld.getObjectCount();
        {
            ScopedExclusiveLock lock(targetRegPath, FILE_SHARE_READ);
            check(lock.isLocked(), "11) Acquired read-only/no-replace Win32 lock on LockedRegProj registry");
            check(!horizon::ProjectManager::openProjectTransactional(lockedProj.projectFile, activeCfg, activeAssets, activeWorld, &err),
                  "11) openProjectTransactional() returns false when target registry is locked");
            check(!err.empty() && err.find("asset registry") != std::string::npos,
                  "11) openProjectTransactional() reports asset registry failure");
            check(activeCfg.name == "ProjectB", "11) Active project remains ProjectB");
            check(activeWorld.findObjectByName("ProjectBMarker") != nullptr && activeWorld.getObjectCount() == expectedCountB,
                  "11) Active world remains ProjectB");
            check(!hasTempRegistryFiles(lockedProj.projectRoot, "asset_registry.hreg"),
                  "11) No leftover temp registry file in LockedRegProj");
        }

        const std::string targetPreservedBytes = readBytes(targetRegPath);
        check(targetPreservedBytes == targetOriginalBytes,
              "11) Target project's existing registry bytes preserved identically after failed open");
    }
#endif

    std::filesystem::remove_all(root, ec);

    if (gFailures == 0)
    {
        std::cout << "ProjectOpenHotfixTest PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "ProjectOpenHotfixTest FAILED (" << gFailures << " error(s))\n";
    return 1;
}
