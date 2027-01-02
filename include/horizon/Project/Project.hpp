/**
 * @file Project.hpp
 * @brief Project configuration (.hproj), templates, and transactional ProjectManager.
 */
#pragma once

#include "horizon/Core/Version.hpp"
#include "horizon/Renderer/GraphicsSettings.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    class AssetManager;
    class World;

    /// @brief Public enumeration ProjectTemplate declared in Project.hpp.
    enum class ProjectTemplate
    {
        Empty3D,
        SkyCollectorCS
    };

    /// @brief Public struct ProjectConfig declared in Project.hpp.
    struct ProjectConfig
    {
        std::string name = "UntitledProject";
        std::string version = "0.1.0";
        std::string engineVersion = kVersionString;
        // Project-relative asset registry path (v0.31+).
        std::string assetRegistryFile = "asset_registry.hreg";
        std::string startupScene = "scenes/main.hscene";
        std::string assetsDir = "assets";
        std::string scenesDir = "scenes";
        std::string scriptsDir = "scripts";
        std::string scriptAssembly = "";
        int windowWidth = 1280;
        int windowHeight = 720;
        QualityPreset defaultQuality = QualityPreset::Medium;

        std::filesystem::path projectRoot;
        std::filesystem::path projectFile;
    };

    /// @brief Public class ProjectManager declared in Project.hpp.
    class ProjectManager
    {
    public:
        static bool save(const ProjectConfig& config, std::string* errorMessage = nullptr);
        static bool load(
            const std::filesystem::path& hprojPath,
            ProjectConfig& outConfig,
            std::string* errorMessage = nullptr
        );

        static bool createProject(
            const std::filesystem::path& parentDir,
            const std::string& projectName,
            ProjectTemplate tmpl,
            ProjectConfig& outConfig,
            std::string* errorMessage = nullptr
        );

        // v0.37.1: Loads .hproj, scans assets, and parses the startup scene into isolated
        // staged instances before committing. On any failure (invalid .hproj, missing
        // startup scene, corrupted startup scene), returns false with a clear error message
        // and leaves outConfig, outAssets, and outWorld completely unchanged.
        static bool openProjectTransactional(
            const std::filesystem::path& hprojPath,
            ProjectConfig& outConfig,
            AssetManager& outAssets,
            World& outWorld,
            std::string* errorMessage = nullptr
        );

        static std::vector<std::filesystem::path> scanAssets(const ProjectConfig& config);
        static std::filesystem::path resolvePath(
            const ProjectConfig& config,
            const std::string& relativeOrAbsolute
        );
        static std::filesystem::path getAssetRegistryPath(const ProjectConfig& config);
    };
}
