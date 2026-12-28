#include "horizon/Project/Project.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scripting/ScriptCompiler.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace horizon
{
    namespace
    {
        std::string qualityToString(QualityPreset p)
        {
            switch (p)
            {
            case QualityPreset::VeryLow: return "very_low";
            case QualityPreset::Low: return "low";
            case QualityPreset::Medium: return "medium";
            case QualityPreset::High: return "high";
            case QualityPreset::Custom: return "custom";
            }
            return "medium";
        }

        QualityPreset stringToQuality(const std::string& s)
        {
            if (s == "very_low") return QualityPreset::VeryLow;
            if (s == "low") return QualityPreset::Low;
            if (s == "high") return QualityPreset::High;
            if (s == "custom") return QualityPreset::Custom;
            return QualityPreset::Medium;
        }

        bool isValidProjectName(const std::string& name, std::string& err)
        {
            if (name.empty()) { err = "Project name cannot be empty."; return false; }
            if (name == "." || name == "..") { err = "Project name cannot be '.' or '..'."; return false; }
            if (name.back() == '.' || name.back() == ' ')
            {
                err = "Project name cannot end with a space or period.";
                return false;
            }
            const std::string invalid = "/\\:*?\"<>|";
            for (unsigned char ch : name)
            {
                if (ch < 32 || invalid.find(static_cast<char>(ch)) != std::string::npos)
                {
                    err = "Project name contains an invalid filename character.";
                    return false;
                }
            }
            return true;
        }

        bool isSafeRelativeSubpath(const std::string& rel)
        {
            if (rel.empty()) return false;
            const std::filesystem::path p(rel);
            if (p.is_absolute()) return false;
            for (const auto& part : p)
            {
                if (part == "..") return false;
            }
            return true;
        }

        std::filesystem::path makeTempProjectPath(const std::filesystem::path& dest)
        {
            static std::atomic<std::uint64_t> counter{ 0 };
            const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
            std::filesystem::path tmp = dest;
            tmp += ".tmp-" + std::to_string(ts) + "-" + std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
            return tmp;
        }

        bool replaceFileAtomic(const std::filesystem::path& tmp, const std::filesystem::path& dest, std::string& err)
        {
#ifdef _WIN32
            if (MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return true;
            err = "Could not finalize project file (Windows error " + std::to_string(GetLastError()) + ").";
            return false;
#else
            if (std::rename(tmp.string().c_str(), dest.string().c_str()) == 0)
                return true;
            err = "Could not finalize project file: " + dest.string();
            return false;
#endif
        }
    }

    bool ProjectManager::save(const ProjectConfig& config, std::string* errorMessage)
    {
        if (config.projectFile.empty())
        {
            if (errorMessage) *errorMessage = "Project file path is empty.";
            return false;
        }

        std::error_code ec;
        if (config.projectFile.has_parent_path())
        {
            std::filesystem::create_directories(config.projectFile.parent_path(), ec);
            if (ec)
            {
                if (errorMessage) *errorMessage = "Could not create project directory: " + ec.message();
                return false;
            }
        }

        const std::filesystem::path tempPath = makeTempProjectPath(config.projectFile);
        {
            std::ofstream file(tempPath, std::ios::out | std::ios::trunc);
            if (!file.is_open())
            {
                if (errorMessage) *errorMessage = "Could not open temporary project file for writing.";
                return false;
            }

            const int safeW = std::clamp(config.windowWidth, 320, 7680);
            const int safeH = std::clamp(config.windowHeight, 240, 4320);

            file << "HORIZON_PROJECT 1\n";
            file << "NAME " << std::quoted(config.name) << "\n";
            file << "VERSION " << std::quoted(config.version) << "\n";
            file << "ENGINE_VERSION " << std::quoted(kVersionString) << "\n";
            file << "STARTUP_SCENE " << std::quoted(config.startupScene) << "\n";
            file << "ASSETS_DIR " << std::quoted(config.assetsDir) << "\n";
            file << "SCENES_DIR " << std::quoted(config.scenesDir) << "\n";
            file << "SCRIPTS_DIR " << std::quoted(config.scriptsDir) << "\n";
            file << "ASSET_REGISTRY " << std::quoted(config.assetRegistryFile) << "\n";
            file << "SCRIPT_ASSEMBLY " << std::quoted(config.scriptAssembly) << "\n";
            file << "WINDOW " << safeW << " " << safeH << "\n";
            file << "QUALITY " << qualityToString(config.defaultQuality) << "\n";
            file << "END_PROJECT\n";
            file.flush();

            if (!file.good())
            {
                file.close();
                std::filesystem::remove(tempPath, ec);
                if (errorMessage) *errorMessage = "Failed writing project file (disk full or I/O error).";
                return false;
            }
        }

        std::string repErr;
        if (!replaceFileAtomic(tempPath, config.projectFile, repErr))
        {
            std::filesystem::remove(tempPath, ec);
            if (errorMessage) *errorMessage = repErr;
            return false;
        }

        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool ProjectManager::load(
        const std::filesystem::path& hprojPath,
        ProjectConfig& outConfig,
        std::string* errorMessage
    )
    {
        if (hprojPath.empty())
        {
            if (errorMessage) *errorMessage = "Project file path is empty.";
            return false;
        }

        std::error_code ec;
        if (!std::filesystem::exists(hprojPath, ec) || !std::filesystem::is_regular_file(hprojPath, ec))
        {
            if (errorMessage) *errorMessage = "Project file does not exist: " + hprojPath.string();
            return false;
        }

        std::ifstream file(hprojPath);
        if (!file.is_open())
        {
            if (errorMessage) *errorMessage = "Could not open project file: " + hprojPath.string();
            return false;
        }

        std::string header;
        int version = 0;
        if (!(file >> header >> version) || header != "HORIZON_PROJECT" || version != 1)
        {
            if (errorMessage) *errorMessage = "Invalid or unsupported Horizon project file.";
            return false;
        }

        ProjectConfig cfg;
        cfg.projectFile = std::filesystem::absolute(hprojPath);
        cfg.projectRoot = cfg.projectFile.parent_path();

        std::string token;
        bool ended = false;
        while (file >> token)
        {
            if (token == "END_PROJECT") { ended = true; break; }
            else if (token == "NAME")
            {
                if (!(file >> std::quoted(cfg.name))) { if (errorMessage) *errorMessage = "Malformed NAME field."; return false; }
            }
            else if (token == "VERSION")
            {
                if (!(file >> std::quoted(cfg.version))) { if (errorMessage) *errorMessage = "Malformed VERSION field."; return false; }
            }
            else if (token == "ENGINE_VERSION")
            {
                if (!(file >> std::quoted(cfg.engineVersion))) { if (errorMessage) *errorMessage = "Malformed ENGINE_VERSION field."; return false; }
            }
            else if (token == "STARTUP_SCENE")
            {
                if (!(file >> std::quoted(cfg.startupScene))) { if (errorMessage) *errorMessage = "Malformed STARTUP_SCENE field."; return false; }
            }
            else if (token == "ASSETS_DIR")
            {
                if (!(file >> std::quoted(cfg.assetsDir))) { if (errorMessage) *errorMessage = "Malformed ASSETS_DIR field."; return false; }
            }
            else if (token == "SCENES_DIR")
            {
                if (!(file >> std::quoted(cfg.scenesDir))) { if (errorMessage) *errorMessage = "Malformed SCENES_DIR field."; return false; }
            }
            else if (token == "SCRIPTS_DIR")
            {
                if (!(file >> std::quoted(cfg.scriptsDir))) { if (errorMessage) *errorMessage = "Malformed SCRIPTS_DIR field."; return false; }
            }
            else if (token == "ASSET_REGISTRY")
            {
                if (!(file >> std::quoted(cfg.assetRegistryFile))) { if (errorMessage) *errorMessage = "Malformed ASSET_REGISTRY field."; return false; }
            }
            else if (token == "SCRIPT_ASSEMBLY")
            {
                if (!(file >> std::quoted(cfg.scriptAssembly))) { if (errorMessage) *errorMessage = "Malformed SCRIPT_ASSEMBLY field."; return false; }
            }
            else if (token == "WINDOW")
            {
                int ww = 0, wh = 0;
                if (!(file >> ww >> wh)) { if (errorMessage) *errorMessage = "Malformed WINDOW field."; return false; }
                cfg.windowWidth = std::clamp(ww, 320, 7680);
                cfg.windowHeight = std::clamp(wh, 240, 4320);
            }
            else if (token == "QUALITY")
            {
                std::string q;
                if (!(file >> q)) { if (errorMessage) *errorMessage = "Malformed QUALITY field."; return false; }
                cfg.defaultQuality = stringToQuality(q);
            }
            else
            {
                if (errorMessage) *errorMessage = "Unknown project token: " + token;
                return false;
            }
        }

        if (!ended)
        {
            if (errorMessage) *errorMessage = "Missing END_PROJECT marker (file may be truncated or corrupted).";
            return false;
        }

        // Validate project-relative subdirectories never escape projectRoot.
        if (cfg.name.empty()) cfg.name = hprojPath.stem().string();
        if (!isSafeRelativeSubpath(cfg.startupScene))
        {
            if (errorMessage) *errorMessage = "Invalid or escaping STARTUP_SCENE path: " + cfg.startupScene;
            return false;
        }
        if (!isSafeRelativeSubpath(cfg.assetsDir)) cfg.assetsDir = "assets";
        if (!isSafeRelativeSubpath(cfg.scenesDir)) cfg.scenesDir = "scenes";
        if (!isSafeRelativeSubpath(cfg.scriptsDir)) cfg.scriptsDir = "scripts";
        if (!isSafeRelativeSubpath(cfg.assetRegistryFile)) cfg.assetRegistryFile = "asset_registry.hreg";
        if (!cfg.scriptAssembly.empty() && !isSafeRelativeSubpath(cfg.scriptAssembly))
        {
            if (errorMessage) *errorMessage = "Invalid or escaping SCRIPT_ASSEMBLY path: " + cfg.scriptAssembly;
            return false;
        }

        outConfig = std::move(cfg);
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool ProjectManager::createProject(
        const std::filesystem::path& parentDir,
        const std::string& projectName,
        ProjectTemplate tmpl,
        ProjectConfig& outConfig,
        std::string* errorMessage
    )
    {
        std::string nameErr;
        if (!isValidProjectName(projectName, nameErr))
        {
            if (errorMessage) *errorMessage = nameErr;
            return false;
        }
        if (parentDir.empty())
        {
            if (errorMessage) *errorMessage = "Parent directory cannot be empty.";
            return false;
        }

        const std::filesystem::path root = std::filesystem::absolute(parentDir / projectName);
        const std::filesystem::path hprojPath = root / (projectName + ".hproj");
        std::error_code ec;
        if (std::filesystem::exists(hprojPath, ec))
        {
            if (errorMessage) *errorMessage = "A project already exists at: " + hprojPath.string();
            return false;
        }

        std::filesystem::create_directories(root / "assets", ec);
        std::filesystem::create_directories(root / "scenes", ec);
        std::filesystem::create_directories(root / "scripts", ec);
        std::filesystem::create_directories(root / "prefabs", ec);
        if (ec)
        {
            if (errorMessage) *errorMessage = "Could not create project folders: " + ec.message();
            return false;
        }

        ProjectConfig cfg;
        cfg.name = projectName;
        cfg.version = "0.1.0";
        cfg.engineVersion = kVersionString;
        cfg.projectRoot = root;
        cfg.projectFile = hprojPath;
        cfg.startupScene = "scenes/main.hscene";

        World starterWorld;
        AssetManager assets;
        if (tmpl == ProjectTemplate::SkyCollectorCS)
        {
            PlayableGame::buildDemoScene(starterWorld, assets);
            cfg.scriptAssembly = "scripts/" + projectName + ".Scripts.dll";
            ScriptCompiler::createScriptTemplate(
                root / "scripts" / "GameController.cs",
                "GameController",
                projectName
            );
        }
        else
        {
            GameObject& sun = starterWorld.createObject("SunLight");
            sun.getLight().enabled = true;
            sun.getLight().type = LightType::Directional;
            sun.getLight().intensity = 1.25f;
            sun.getLight().direction = Vec3(-0.45f, -1.0f, -0.35f);

            GameObject& ground = starterWorld.createObject("Ground");
            ground.getTransform().position = Vec3(0.0f, -0.5f, 0.0f);
            ground.getTransform().scale = Vec3(14.0f, 1.0f, 14.0f);
            ground.getMaterial().color = Vec3(0.32f, 0.34f, 0.37f);
            ground.getMaterial().albedoMap = "grid";
            ground.getMaterial().roughness = 0.72f;
            ground.setMesh(assets.getOrCreatePrimitive(MeshType::Cube));
            ground.getPhysics().enabled = true;
            ground.getPhysics().type = BodyType::Static;

            GameObject& cube = starterWorld.createObject("BrassCube");
            cube.getTransform().position = Vec3(0.0f, 0.5f, 0.0f);
            cube.getMaterial().color = Vec3(0.77f, 0.61f, 0.31f);
            cube.getMaterial().metallic = 0.85f;
            cube.getMaterial().roughness = 0.28f;
            cube.setMesh(assets.getOrCreatePrimitive(MeshType::Cube));
        }

        if (!SceneSerializer::save(starterWorld, (root / cfg.startupScene).string(), errorMessage))
        {
            return false;
        }
        if (!save(cfg, errorMessage))
        {
            return false;
        }
        AssetRegistry registry;
        registry.scanDirectory(root, cfg.assetsDir);
        registry.save(getAssetRegistryPath(cfg));

        outConfig = std::move(cfg);
        return true;
    }

    bool ProjectManager::openProjectTransactional(
        const std::filesystem::path& hprojPath,
        ProjectConfig& outConfig,
        AssetManager& outAssets,
        World& outWorld,
        std::string* errorMessage
    )
    {
        ProjectConfig candidateCfg;
        std::string err;
        if (!load(hprojPath, candidateCfg, &err))
        {
            if (errorMessage) *errorMessage = err;
            return false;
        }

        AssetManager candidateAssets;
        candidateAssets.setProjectRoot(candidateCfg.projectRoot);
        const auto regPath = getAssetRegistryPath(candidateCfg);
        candidateAssets.getRegistry().load(regPath);
        candidateAssets.importProjectAssets(candidateCfg.assetsDir);

        const auto sceneFile = resolvePath(candidateCfg, candidateCfg.startupScene);
        World candidateWorld;
        std::string sceneErr;
        if (!SceneSerializer::load(sceneFile.string(), candidateWorld, &sceneErr, candidateCfg.projectRoot, &candidateAssets))
        {
            if (errorMessage)
            {
                *errorMessage = "Failed to load startup scene '" + sceneFile.string() + "': " + sceneErr;
            }
            return false;
        }

        // Only persist the refreshed registry and commit state once config, startup scene, and registry save all succeeded!
        std::string regSaveErr;
        if (!candidateAssets.getRegistry().save(regPath, &regSaveErr))
        {
            if (errorMessage)
            {
                *errorMessage = "Failed to save asset registry '" + regPath.string() + "': " + regSaveErr;
            }
            return false;
        }
        outConfig = std::move(candidateCfg);
        outAssets.swap(candidateAssets);
        outWorld.swap(candidateWorld);

        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::vector<std::filesystem::path> ProjectManager::scanAssets(const ProjectConfig& config)
    {
        std::vector<std::filesystem::path> found;
        const std::filesystem::path dirs[] = {
            config.projectRoot / config.assetsDir,
            config.projectRoot / config.scenesDir,
            config.projectRoot / config.scriptsDir,
            config.projectRoot / "prefabs"
        };

        std::error_code ec;
        for (const auto& dir : dirs)
        {
            if (!std::filesystem::is_directory(dir, ec)) continue;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec))
            {
                if (entry.is_regular_file(ec))
                {
                    found.push_back(entry.path());
                }
            }
        }
        std::sort(found.begin(), found.end());
        return found;
    }

    std::filesystem::path ProjectManager::resolvePath(
        const ProjectConfig& config,
        const std::string& relativeOrAbsolute
    )
    {
        const std::filesystem::path p(relativeOrAbsolute);
        if (p.is_absolute()) return p;
        return config.projectRoot / p;
    }

    std::filesystem::path ProjectManager::getAssetRegistryPath(const ProjectConfig& config)
    {
        return resolvePath(config, config.assetRegistryFile.empty() ? "asset_registry.hreg" : config.assetRegistryFile);
    }
}
