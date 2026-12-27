#include "horizon/Project/BuildPipeline.hpp"

#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Scripting/DotNetHost.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string profileToString(ExportProfile p)
        {
            return p == ExportProfile::Development ? "Development" : "Release";
        }

        std::string profileSubdirName(ExportProfile p)
        {
            return p == ExportProfile::Development ? "development" : "release";
        }

        std::string currentUtcTimestamp()
        {
            const auto now = std::chrono::system_clock::now();
            const std::time_t t = std::chrono::system_clock::to_time_t(now);
            std::tm tmBuf{};
#ifdef _WIN32
            gmtime_s(&tmBuf, &t);
#else
            gmtime_r(&t, &tmBuf);
#endif
            std::ostringstream oss;
            oss << std::put_time(&tmBuf, "%Y-%m-%dT%H:%M:%SZ");
            return oss.str();
        }

        std::string uniqueStagingSuffix()
        {
            const auto ns = std::chrono::steady_clock::now().time_since_epoch().count();
            return ".staging-" + std::to_string(ns);
        }

        bool copySafe(
            const std::filesystem::path& src,
            const std::filesystem::path& dst,
            ExportReport& report
        )
        {
            std::error_code ec;
            if (!std::filesystem::exists(src, ec) || ec)
            {
                report.errors.push_back("Missing required file: " + src.string());
                return false;
            }
            if (dst.has_parent_path())
            {
                std::filesystem::create_directories(dst.parent_path(), ec);
                if (ec)
                {
                    report.errors.push_back("Failed to create directory '" + dst.parent_path().string() + "': " + ec.message());
                    return false;
                }
            }
            std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                report.errors.push_back("Failed to copy '" + src.string() + "' -> '" + dst.string() + "': " + ec.message());
                return false;
            }
            if (!std::filesystem::exists(dst, ec) || ec)
            {
                report.errors.push_back("Post-copy verification failed for: " + dst.string());
                return false;
            }
            report.copiedFiles.push_back(dst.string());
            return true;
        }
    }

    std::filesystem::path BuildPipeline::resolveBinaryDirForProfile(
        const std::filesystem::path& hintDir,
        ExportProfile profile
    )
    {
        const std::string want = profileSubdirName(profile);
        std::error_code ec;

        // Case 1: hintDir directly contains "development" or "release" subdirectories (e.g. "<repo>/build").
        const auto directChild = hintDir / want;
        if (std::filesystem::is_directory(directChild, ec) && !ec)
        {
            return directChild;
        }

        // Case 2: hintDir itself is named "development" or "release" -> return sibling matching profile.
        const std::string leaf = hintDir.filename().string();
        if (leaf == "development" || leaf == "release")
        {
            if (leaf == want) return hintDir;
            const auto sibling = hintDir.parent_path() / want;
            if (std::filesystem::is_directory(sibling, ec) && !ec)
            {
                return sibling;
            }
            // Requested profile directory does not exist — return sibling anyway so validation
            // reports the missing profile binary honestly instead of silently exporting the wrong one.
            return sibling;
        }

        // Case 3: explicit custom directory (e.g. dist/ or unit test temp directory).
        return hintDir;
    }

    ExportReport BuildPipeline::validateProject(
        const ProjectConfig& config,
        const std::filesystem::path& engineBinaryDir,
        ExportProfile profile
    )
    {
        ExportReport report;
        report.profile = profile;
        report.buildTimestamp = currentUtcTimestamp();
        report.selectedBinaryDir = resolveBinaryDirForProfile(engineBinaryDir, profile);
        report.selectedExecutable = report.selectedBinaryDir / "Horizon.exe";

        std::error_code ec;

        if (!std::filesystem::exists(report.selectedExecutable, ec) || ec)
        {
            report.errors.push_back(
                "Engine " + profileToString(profile) + " executable not found: " + report.selectedExecutable.string()
            );
        }

        // Check project root and startup scene.
        if (config.projectRoot.empty() || !std::filesystem::is_directory(config.projectRoot, ec) || ec)
        {
            report.errors.push_back("Project root directory does not exist: " + config.projectRoot.string());
        }

        if (config.startupScene.empty())
        {
            report.errors.push_back("Startup scene path is empty in project configuration.");
        }
        else
        {
            std::filesystem::path scenePath;
            std::string migrated;
            std::string pathErr;
            if (!PathResolver::resolveInProject(config.projectRoot, config.startupScene, scenePath, &migrated, &pathErr))
            {
                report.errors.push_back("Invalid startup scene path '" + config.startupScene + "': " + pathErr);
            }
            else if (!std::filesystem::exists(scenePath, ec) || ec)
            {
                report.errors.push_back("Startup scene missing: " + scenePath.string());
            }
        }

        // Check required script assembly strictly: configured scripts must exist!
        const bool requiresManaged = !config.scriptAssembly.empty();
        if (requiresManaged)
        {
            const auto dllPath = ProjectManager::resolvePath(config, config.scriptAssembly);
            if (!std::filesystem::exists(dllPath, ec) || ec)
            {
                report.errors.push_back("Required C# script assembly missing: " + dllPath.string());
            }
        }

        // Check managed runtime files (required when project uses C# scripts, warning otherwise).
        const char* managedFiles[] = {
            "Horizon.Core.dll",
            "Horizon.Runtime.dll",
            "Horizon.runtimeconfig.json"
        };
        for (const char* f : managedFiles)
        {
            const auto p = report.selectedBinaryDir / "managed" / f;
            if (!std::filesystem::exists(p, ec) || ec)
            {
                if (requiresManaged)
                    report.errors.push_back("Required managed runtime file missing: " + p.string());
                else
                    report.warnings.push_back("Managed file not found (C# scripting unavailable): " + p.string());
            }
        }

        if (DotNetHost::findHostFxrLibrary().empty())
        {
            if (requiresManaged)
                report.warnings.push_back(".NET 8+ Runtime (hostfxr) not detected on this build machine; target machine must have .NET 8+ installed.");
            else
                report.warnings.push_back(".NET 8+ Runtime (hostfxr) not detected on this system.");
        }

        // Validate project configuration file if specified.
        if (!config.projectFile.empty() && (!std::filesystem::exists(config.projectFile, ec) || ec))
        {
            report.warnings.push_back("Project file not found on disk: " + config.projectFile.string());
        }

        // Validate asset registry if present.
        if (!config.assetRegistryFile.empty())
        {
            const auto regPath = ProjectManager::getAssetRegistryPath(config);
            if (!std::filesystem::exists(regPath, ec) || ec)
            {
                report.warnings.push_back("Asset registry not found (will rely on direct assets directory copy): " + regPath.string());
            }
            else
            {
                AssetRegistry reg;
                std::string regErr;
                if (reg.load(regPath, &regErr))
                {
                    for (const auto& rec : reg.getAllRecords())
                    {
                        const auto full = config.projectRoot / rec.relativePath;
                        if (rec.missing || !std::filesystem::exists(full, ec) || ec)
                        {
                            report.warnings.push_back("Registered asset missing from project: " + rec.relativePath);
                        }
                    }
                }
                else
                {
                    report.warnings.push_back("Could not parse asset registry '" + regPath.string() + "': " + regErr);
                }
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
        ExportReport report = validateProject(config, engineBinaryDir, profile);
        report.outputDirectory = outputDirectory;
        if (!report.success)
        {
            return report;
        }

        std::error_code ec;
        if (outputDirectory.empty())
        {
            report.success = false;
            report.errors.push_back("Export output directory is empty.");
            return report;
        }

        // Ensure parent of outputDirectory exists so staging dir sits on the same filesystem.
        const auto absOutput = std::filesystem::absolute(outputDirectory, ec);
        if (ec)
        {
            report.success = false;
            report.errors.push_back("Invalid export output directory: " + ec.message());
            return report;
        }
        if (absOutput.has_parent_path())
        {
            std::filesystem::create_directories(absOutput.parent_path(), ec);
            if (ec)
            {
                report.success = false;
                report.errors.push_back("Cannot create export parent directory: " + ec.message());
                return report;
            }
        }

        const std::filesystem::path stagingDir =
            absOutput.parent_path() / (absOutput.filename().string() + uniqueStagingSuffix());

        auto cleanupStaging = [&]() {
            std::error_code rmEc;
            std::filesystem::remove_all(stagingDir, rmEc);
        };

        std::filesystem::create_directories(stagingDir, ec);
        if (ec)
        {
            report.success = false;
            report.errors.push_back("Cannot create staging directory '" + stagingDir.string() + "': " + ec.message());
            return report;
        }

        const std::filesystem::path binDir = report.selectedBinaryDir;

        // 1. Copy runtime executable matching the selected profile.
        copySafe(report.selectedExecutable, stagingDir / (config.name + ".exe"), report);

        // 2. Copy managed C# runtime assemblies.
        const char* managedFiles[] = {
            "Horizon.Core.dll",
            "Horizon.Runtime.dll",
            "Horizon.runtimeconfig.json"
        };
        const bool requiresManaged = !config.scriptAssembly.empty();
        for (const char* f : managedFiles)
        {
            const auto src = binDir / "managed" / f;
            if (requiresManaged || std::filesystem::exists(src, ec))
            {
                copySafe(src, stagingDir / "managed" / f, report);
            }
        }

        // 3. Copy project config, asset registry (if present), & startup scene.
        if (!config.projectFile.empty() && std::filesystem::exists(config.projectFile, ec))
        {
            copySafe(config.projectFile, stagingDir / (config.name + ".hproj"), report);
        }
        else
        {
            // Synthesize portable .hproj in staging dir so RunGame.bat always works.
            ProjectConfig portable = config;
            portable.projectFile = stagingDir / (config.name + ".hproj");
            std::string saveErr;
            if (!ProjectManager::save(portable, &saveErr))
            {
                report.errors.push_back("Failed to write portable project file: " + saveErr);
            }
            else
            {
                report.copiedFiles.push_back(portable.projectFile.string());
            }
        }

        if (!config.assetRegistryFile.empty())
        {
            const auto regSrc = ProjectManager::getAssetRegistryPath(config);
            if (std::filesystem::exists(regSrc, ec) && !ec)
            {
                copySafe(regSrc, stagingDir / config.assetRegistryFile, report);
            }
        }

        const auto sceneSrc = ProjectManager::resolvePath(config, config.startupScene);
        copySafe(sceneSrc, stagingDir / config.startupScene, report);

        // 4. Copy required script assembly (already validated to exist if configured).
        if (!config.scriptAssembly.empty())
        {
            const auto scriptSrc = ProjectManager::resolvePath(config, config.scriptAssembly);
            copySafe(scriptSrc, stagingDir / config.scriptAssembly, report);
        }

        // 5. Copy project assets folder recursively (preserving nested directory structure).
        const auto assetsSrc = config.projectRoot / config.assetsDir;
        if (std::filesystem::is_directory(assetsSrc, ec) && !ec)
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(assetsSrc, ec))
            {
                if (ec)
                {
                    report.errors.push_back("Failed iterating assets directory: " + ec.message());
                    break;
                }
                if (!entry.is_regular_file(ec)) continue;
                const auto rel = std::filesystem::relative(entry.path(), assetsSrc, ec);
                if (ec)
                {
                    report.errors.push_back("Failed computing relative asset path: " + ec.message());
                    break;
                }
                if (copySafe(entry.path(), stagingDir / config.assetsDir / rel, report))
                {
                    ++report.includedAssetCount;
                }
            }
        }

        // 6. Write launcher script & rich export manifest.
        if (report.errors.empty())
        {
            std::ofstream manifest(stagingDir / "export_manifest.txt", std::ios::out | std::ios::trunc);
            if (!manifest.is_open())
            {
                report.errors.push_back("Failed to create export_manifest.txt");
            }
            else
            {
                manifest << "Game: " << config.name << "\n";
                manifest << "ProjectVersion: " << config.version << "\n";
                manifest << "Engine: " << kEngineTitle << "\n";
                manifest << "EngineVersion: " << kVersionString << "\n";
                manifest << "Profile: " << profileToString(profile) << "\n";
                manifest << "SourceExecutable: " << report.selectedExecutable.string() << "\n";
                manifest << "BuildTimestamp: " << report.buildTimestamp << "\n";
                manifest << "StartupScene: " << config.startupScene << "\n";
                manifest << "ScriptAssembly: " << (config.scriptAssembly.empty() ? "(none)" : config.scriptAssembly) << "\n";
                manifest << "AssetRegistry: " << (config.assetRegistryFile.empty() ? "(none)" : config.assetRegistryFile) << "\n";
                manifest << "RuntimeRequirements: "
                         << (requiresManaged ? ".NET 8+ Runtime (hostfxr); OpenGL 3.3 Core" : "OpenGL 3.3 Core")
                         << "\n";
                manifest << "IncludedAssetCount: " << report.includedAssetCount << "\n";
                manifest << "Files: " << report.copiedFiles.size() << "\n";
                manifest << "Status: SUCCESS\n";
                manifest.flush();
                if (!manifest.good())
                {
                    report.errors.push_back("Failed writing export_manifest.txt");
                }
            }
        }

        if (report.errors.empty())
        {
            std::ofstream bat(stagingDir / "RunGame.bat", std::ios::out | std::ios::trunc);
            if (!bat.is_open())
            {
                report.errors.push_back("Failed to create RunGame.bat");
            }
            else
            {
                bat << "@echo off\r\n";
                bat << "cd /d \"%~dp0\"\r\n";
                bat << "\"" << config.name << ".exe\" --game \"" << config.name << ".hproj\"\r\n";
                bat.flush();
                if (!bat.good())
                {
                    report.errors.push_back("Failed writing RunGame.bat");
                }
            }
        }

        // 7. Abort and clean up staging dir if ANY error occurred during export.
        if (!report.errors.empty())
        {
            cleanupStaging();
            report.copiedFiles.clear();
            report.includedAssetCount = 0;
            report.success = false;
            return report;
        }

        // 8. Promote staging directory to final outputDirectory atomically (same parent volume).
        if (std::filesystem::exists(absOutput, ec))
        {
            std::filesystem::remove_all(absOutput, ec);
            if (ec)
            {
                cleanupStaging();
                report.errors.push_back("Failed replacing existing export directory '" + absOutput.string() + "': " + ec.message());
                report.success = false;
                return report;
            }
        }

        std::filesystem::rename(stagingDir, absOutput, ec);
        if (ec)
        {
            // Cross-device rename fallback: copy recursively then remove staging.
            ec.clear();
            std::filesystem::copy(stagingDir, absOutput, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                cleanupStaging();
                report.errors.push_back("Failed finalizing export directory '" + absOutput.string() + "': " + ec.message());
                report.success = false;
                return report;
            }
            cleanupStaging();
        }

        // Rewrite copiedFiles entries to reflect final outputDirectory instead of stagingDir.
        for (auto& f : report.copiedFiles)
        {
            const auto stagingPrefix = stagingDir.string();
            if (f.rfind(stagingPrefix, 0) == 0)
            {
                f = absOutput.string() + f.substr(stagingPrefix.size());
            }
        }

        report.outputDirectory = absOutput;
        report.success = true;
        return report;
    }
}
