#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    struct ScriptDiagnostic
    {
        std::string file;
        int line = 0;
        int column = 0;
        std::string severity; // "error" or "warning"
        std::string code;
        std::string message;
    };

    struct ScriptCompileResult
    {
        bool success = false;
        std::string outputAssembly;
        std::string diagnostics;
        std::vector<ScriptDiagnostic> parsedDiagnostics;
    };

    struct DotNetSdkStatus
    {
        bool hasSdk = false;
        bool hasRuntime = false;
        bool hasRoslynCompiler = false;
        std::string sdkVersion;
        std::string runtimeVersion;
        std::string guidance;
    };

    enum class ScriptTemplateKind
    {
        Behaviour,
        PlayerController,
        TriggerZone,
        Rotator
    };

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
