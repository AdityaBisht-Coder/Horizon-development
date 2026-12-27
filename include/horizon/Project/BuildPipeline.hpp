#pragma once

#include "horizon/Project/Project.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    enum class ExportProfile
    {
        Development,
        Release
    };

    struct ExportReport
    {
        bool success = false;
        std::filesystem::path outputDirectory;
        std::vector<std::string> copiedFiles;
        std::vector<std::string> warnings;
        std::vector<std::string> errors;
    };

    class BuildPipeline
    {
    public:
        static ExportReport validateProject(
            const ProjectConfig& config,
            const std::filesystem::path& engineBinaryDir
        );

        static ExportReport exportStandaloneGame(
            const ProjectConfig& config,
            const std::filesystem::path& engineBinaryDir,
            const std::filesystem::path& outputDirectory,
            ExportProfile profile = ExportProfile::Release
        );
    };
}
