/**
 * @file BuildPipeline.hpp
 * @brief Validated atomic staged standalone game exporter and manifest generator.
 */
#pragma once

#include "horizon/Project/Project.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration ExportProfile declared in BuildPipeline.hpp.
    enum class ExportProfile
    {
        Development,
        Release
    };

    /// @brief Public struct ExportReport declared in BuildPipeline.hpp.
    struct ExportReport
    {
        bool success = false;
        ExportProfile profile = ExportProfile::Release;
        std::filesystem::path selectedBinaryDir;
        std::filesystem::path selectedExecutable;
        std::filesystem::path outputDirectory;
        std::string buildTimestamp;
        std::size_t includedAssetCount = 0;
        std::vector<std::string> copiedFiles;
        std::vector<std::string> warnings;
        std::vector<std::string> errors;
    };

    /// @brief Public class BuildPipeline declared in BuildPipeline.hpp.
    class BuildPipeline
    {
    public:
        // Resolves the binary directory for a specific profile:
        // - If hintDir contains "development"/"release" subdirectories, selects the matching one.
        // - If hintDir itself is named "development" or "release", switches to the matching sibling.
        // - Otherwise returns hintDir as provided (e.g. custom binary dir or packaged dist).
        static std::filesystem::path resolveBinaryDirForProfile(
            const std::filesystem::path& hintDir,
            ExportProfile profile
        );

        static ExportReport validateProject(
            const ProjectConfig& config,
            const std::filesystem::path& engineBinaryDir,
            ExportProfile profile = ExportProfile::Release
        );

        // Performs an atomic staged export: copies all files into a temporary staging directory,
        // verifies all required artifacts exist, writes export_manifest.txt and RunGame.bat,
        // and only promotes the staging directory to outputDirectory on complete success.
        static ExportReport exportStandaloneGame(
            const ProjectConfig& config,
            const std::filesystem::path& engineBinaryDir,
            const std::filesystem::path& outputDirectory,
            ExportProfile profile = ExportProfile::Release
        );
    };
}
