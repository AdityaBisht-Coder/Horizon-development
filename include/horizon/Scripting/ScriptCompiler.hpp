/**
 * @file ScriptCompiler.hpp
 * @brief Roslyn C# compiler discovery, diagnostic parser, and template generator.
 */
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public struct ScriptDiagnostic declared in ScriptCompiler.hpp.
    struct ScriptDiagnostic
    {
        std::string file;
        int line = 0;
        int column = 0;
        std::string severity; // "error" or "warning"
        std::string code;
        std::string message;
    };

    /// @brief Public struct ScriptCompileResult declared in ScriptCompiler.hpp.
    struct ScriptCompileResult
    {
        bool success = false;
        std::string outputAssembly;
        std::string diagnostics;
        std::vector<ScriptDiagnostic> parsedDiagnostics;
    };

    /// @brief Public struct DotNetSdkStatus declared in ScriptCompiler.hpp.
    struct DotNetSdkStatus
    {
        bool hasSdk = false;
        bool hasRuntime = false;
        bool hasRoslynCompiler = false;
        std::string sdkVersion;
        std::string runtimeVersion;
        std::string guidance;
    };

    /// @brief Public enumeration ScriptTemplateKind declared in ScriptCompiler.hpp.
    enum class ScriptTemplateKind
    {
        Behaviour,
        PlayerController,
        TriggerZone,
        Rotator
    };

    /// @brief Public class ScriptCompiler declared in ScriptCompiler.hpp.
    class ScriptCompiler
    {
    public:
        static void setConfiguredCompilerPath(const std::filesystem::path& path);
        static std::filesystem::path getConfiguredCompilerPath();
        static std::filesystem::path findCSharpCompiler();
        static DotNetSdkStatus detectDotNetEnvironment();

        static ScriptCompileResult compileScripts(
            const std::vector<std::filesystem::path>& sourceFiles,
            const std::filesystem::path& outputDll,
            const std::filesystem::path& horizonCoreDll,
            const std::vector<std::filesystem::path>& extraReferences = {},
            bool generatePortablePdb = true
        );

        static bool createScriptTemplate(
            const std::filesystem::path& filePath,
            const std::string& className,
            const std::string& namespaceName = "GameScripts",
            std::string* errorMessage = nullptr,
            ScriptTemplateKind kind = ScriptTemplateKind::Behaviour
        );

        static bool generateCsProj(
            const std::filesystem::path& outputPath,
            const std::string& projectName,
            const std::filesystem::path& horizonCoreDll,
            std::string* errorMessage = nullptr
        );
    };
}
