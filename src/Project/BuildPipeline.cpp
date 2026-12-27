#include "horizon/Project/BuildPipeline.hpp"

#include "horizon/Core/Version.hpp"
#include "horizon/Scripting/DotNetHost.hpp"

#include <fstream>

namespace horizon
{
    namespace
    {
        bool copySafe(
            const std::filesystem::path& src,
            const std::filesystem::path& dst,
            ExportReport& report
        )
        {
            std::error_code ec;
            if (!std::filesystem::exists(src, ec))
            {
                report.errors.push_back("Missing required file: " + src.string());
                return false;
            }
            if (dst.has_parent_path())
            {
                std::filesystem::create_directories(dst.parent_path(), ec);
            }
            std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                report.errors.push_back("Failed to copy '" + src.string() + "': " + ec.message());
                return false;
            }
            report.copiedFiles.push_back(dst.string());
            return true;
        }
    }

    ExportReport BuildPipeline::validateProject(
        const ProjectConfig& config,
        const std::filesystem::path& engineBinaryDir
    )
    {
        ExportReport report;
        std::error_code ec;

        const std::filesystem::path exePath = engineBinaryDir / "Horizon.exe";
        if (!std::filesystem::exists(exePath, ec))
        {
            report.errors.push_back("Engine executable not found: " + exePath.string());
        }

        const char* managedFiles[] = {
            "Horizon.Core.dll",
            "Horizon.Runtime.dll",
            "Horizon.runtimeconfig.json"
        };
        for (const char* f : managedFiles)
        {
            const auto p = engineBinaryDir / "managed" / f;
            if (!std::filesystem::exists(p, ec))
            {
                report.warnings.push_back("Managed file not found (C# scripting may be unavailable): " + p.string());
            }
        }

        if (DotNetHost::findHostFxrLibrary().empty())
        {
            report.warnings.push_back(".NET 8+ Runtime (hostfxr) not detected on this system.");
        }

        const auto scenePath = ProjectManager::resolvePath(config, config.startupScene);
        if (!std::filesystem::exists(scenePath, ec))
        {
            report.errors.push_back("Startup scene missing: " + scenePath.string());
        }

        if (!config.scriptAssembly.empty())
        {
            const auto dllPath = ProjectManager::resolvePath(config, config.scriptAssembly);
            if (!std::filesystem::exists(dllPath, ec))
            {
                report.warnings.push_back("Configured script assembly not yet built: " + dllPath.string());
            }
        }

        report.success = report.errors.empty();
        return report;
    }

    ExportReport BuildPipeline::exportStandaloneGame(
        const ProjectConfig& config,
        const std::filesystem::path& engineBinaryDir,
        const std::filesystem::path& outputDirectory,
        ExportProfile profile
    )
    {
        ExportReport report = validateProject(config, engineBinaryDir);
        report.outputDirectory = outputDirectory;
        if (!report.success)
        {
            return report;
        }

        std::error_code ec;
        std::filesystem::create_directories(outputDirectory, ec);
        if (ec)
        {
            report.success = false;
            report.errors.push_back("Cannot create export directory: " + ec.message());
            return report;
        }

        // 1. Copy runtime executable.
        copySafe(engineBinaryDir / "Horizon.exe", outputDirectory / (config.name + ".exe"), report);

        // 2. Copy managed C# runtime assemblies.
        const char* managedFiles[] = {
            "Horizon.Core.dll",
            "Horizon.Runtime.dll",
            "Horizon.runtimeconfig.json"
        };
        for (const char* f : managedFiles)
        {
            const auto src = engineBinaryDir / "managed" / f;
            if (std::filesystem::exists(src, ec))
            {
                copySafe(src, outputDirectory / "managed" / f, report);
            }
        }

        // 3. Copy project config & startup scene.
        if (!config.projectFile.empty() && std::filesystem::exists(config.projectFile, ec))
        {
            copySafe(config.projectFile, outputDirectory / (config.name + ".hproj"), report);
        }

        const auto sceneSrc = ProjectManager::resolvePath(config, config.startupScene);
        copySafe(sceneSrc, outputDirectory / config.startupScene, report);

        // 4. Copy script assembly if present.
        if (!config.scriptAssembly.empty())
        {
            const auto scriptSrc = ProjectManager::resolvePath(config, config.scriptAssembly);
            if (std::filesystem::exists(scriptSrc, ec))
            {
                copySafe(scriptSrc, outputDirectory / config.scriptAssembly, report);
            }
        }

        // 5. Copy project assets folder if present.
        const auto assetsSrc = config.projectRoot / config.assetsDir;
        if (std::filesystem::is_directory(assetsSrc, ec))
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(assetsSrc, ec))
            {
                if (!entry.is_regular_file(ec)) continue;
                const auto rel = std::filesystem::relative(entry.path(), assetsSrc, ec);
                copySafe(entry.path(), outputDirectory / config.assetsDir / rel, report);
            }
        }

        // 6. Write launcher script & export manifest.
        {
            std::ofstream manifest(outputDirectory / "export_manifest.txt", std::ios::out | std::ios::trunc);
            manifest << "Game: " << config.name << " (" << config.version << ")\n";
            manifest << "Engine: " << kEngineTitle << "\n";
            manifest << "Profile: " << (profile == ExportProfile::Release ? "Release" : "Development") << "\n";
            manifest << "StartupScene: " << config.startupScene << "\n";
            manifest << "Files: " << report.copiedFiles.size() << "\n";
        }
        {
            std::ofstream bat(outputDirectory / "RunGame.bat", std::ios::out | std::ios::trunc);
            bat << "@echo off\r\n";
            bat << "\"" << config.name << ".exe\" --game \"" << config.name << ".hproj\"\r\n";
        }

        report.success = report.errors.empty();
        return report;
    }
}
