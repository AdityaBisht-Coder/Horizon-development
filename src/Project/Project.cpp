#include "horizon/Project/Project.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scripting/ScriptCompiler.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string qualityToString(QualityPreset p)
        {
            switch (p)
            {
            case QualityPreset::Low: return "low";
            case QualityPreset::Medium: return "medium";
            case QualityPreset::High: return "high";
            }
            return "medium";
        }

        QualityPreset stringToQuality(const std::string& s)
        {
            if (s == "low") return QualityPreset::Low;
            if (s == "high") return QualityPreset::High;
            return QualityPreset::Medium;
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
        }

        std::ofstream file(config.projectFile, std::ios::out | std::ios::trunc);
        if (!file.is_open())
        {
            if (errorMessage) *errorMessage = "Could not open project file for writing.";
            return false;
        }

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
        file << "WINDOW " << config.windowWidth << " " << config.windowHeight << "\n";
        file << "QUALITY " << qualityToString(config.defaultQuality) << "\n";
        file << "END_PROJECT\n";

        if (!file.good())
        {
            if (errorMessage) *errorMessage = "Failed writing project file.";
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
            else if (token == "NAME") file >> std::quoted(cfg.name);
            else if (token == "VERSION") file >> std::quoted(cfg.version);
            else if (token == "ENGINE_VERSION") file >> std::quoted(cfg.engineVersion);
            else if (token == "STARTUP_SCENE") file >> std::quoted(cfg.startupScene);
            else if (token == "ASSETS_DIR") file >> std::quoted(cfg.assetsDir);
            else if (token == "SCENES_DIR") file >> std::quoted(cfg.scenesDir);
            else if (token == "SCRIPTS_DIR") file >> std::quoted(cfg.scriptsDir);
            else if (token == "ASSET_REGISTRY") file >> std::quoted(cfg.assetRegistryFile);
            else if (token == "SCRIPT_ASSEMBLY") file >> std::quoted(cfg.scriptAssembly);
            else if (token == "WINDOW") file >> cfg.windowWidth >> cfg.windowHeight;
            else if (token == "QUALITY")
            {
                std::string q;
                file >> q;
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
            if (errorMessage) *errorMessage = "Missing END_PROJECT marker.";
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
        if (projectName.empty())
        {
            if (errorMessage) *errorMessage = "Project name cannot be empty.";
            return false;
        }

        const std::filesystem::path root = std::filesystem::absolute(parentDir / projectName);
        std::error_code ec;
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
        cfg.projectFile = root / (projectName + ".hproj");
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
