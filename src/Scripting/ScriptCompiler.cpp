#include "horizon/Scripting/ScriptCompiler.hpp"

#include "horizon/Scripting/DotNetHost.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string runProcessCapture(const std::string& commandLine, int& outExitCode)
        {
            std::string output;
#ifdef _WIN32
            FILE* pipe = _popen(commandLine.c_str(), "r");
#else
            FILE* pipe = popen(commandLine.c_str(), "r");
#endif
            if (!pipe)
            {
                outExitCode = -1;
                return "Failed to launch process.";
            }
            char buffer[512];
            while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) output += buffer;
#ifdef _WIN32
            outExitCode = _pclose(pipe);
#else
            outExitCode = pclose(pipe);
#endif
            return output;
        }

        std::vector<ScriptDiagnostic> parseDiagnostics(const std::string& raw)
        {
            std::vector<ScriptDiagnostic> items;
            // Matches: path(line,col): error CSxxxx: message
            const std::regex pattern(R"((.+)\((\d+),(\d+)\):\s*(error|warning)\s+(CS\d+):\s*(.+))");
            std::istringstream iss(raw);
            std::string line;
            while (std::getline(iss, line))
            {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                std::smatch m;
                if (std::regex_search(line, m, pattern))
                {
                    ScriptDiagnostic d;
                    d.file = m[1].str();
                    d.line = std::atoi(m[2].str().c_str());
                    d.column = std::atoi(m[3].str().c_str());
                    d.severity = m[4].str();
                    d.code = m[5].str();
                    d.message = m[6].str();
                    items.push_back(std::move(d));
                }
            }
            return items;
        }
    }

    namespace
    {
        std::filesystem::path gConfiguredCompilerPath;

        std::string getEnvVar(const char* name)
        {
#ifdef _MSC_VER
            char* val = nullptr;
            size_t len = 0;
            if (_dupenv_s(&val, &len, name) != 0 || !val) return {};
            std::string res(val);
            std::free(val);
            return res;
#else
            const char* val = std::getenv(name);
            return val ? std::string(val) : std::string{};
#endif
        }
    }

    void ScriptCompiler::setConfiguredCompilerPath(const std::filesystem::path& path)
    {
        gConfiguredCompilerPath = path;
    }

    std::filesystem::path ScriptCompiler::getConfiguredCompilerPath()
    {
        return gConfiguredCompilerPath;
    }

    std::filesystem::path ScriptCompiler::findCSharpCompiler()
    {
        std::error_code ec;

        // 1. Explicit user-configured compiler path.
        if (!gConfiguredCompilerPath.empty() && std::filesystem::exists(gConfiguredCompilerPath, ec))
        {
            return gConfiguredCompilerPath;
        }

        // 2. Environment variables (HORIZON_CSC, CSC).
        for (const char* envName : { "HORIZON_CSC", "CSC" })
        {
            const std::string envVal = getEnvVar(envName);
            if (!envVal.empty() && std::filesystem::exists(envVal, ec))
            {
                return std::filesystem::path(envVal);
            }
        }

        // 3. Visual Studio Build Tools / IDE Roslyn compiler discovery on Windows.
#ifdef _WIN32
        const char* candidates[] = {
            "C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/MSBuild/Current/Bin/Roslyn/csc.exe",
            "C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/Roslyn/csc.exe",
            "C:/Program Files/Microsoft Visual Studio/2022/Professional/MSBuild/Current/Bin/Roslyn/csc.exe",
            "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/MSBuild/Current/Bin/Roslyn/csc.exe",
            "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/MSBuild/Current/Bin/Roslyn/csc.exe"
        };
        for (const char* path : candidates)
        {
            if (std::filesystem::exists(path, ec)) return path;
        }
#endif

        // 4. dotnet CLI fallback (checked if SDK exists).
#ifdef _WIN32
        if (std::filesystem::exists("C:/Program Files/dotnet/sdk", ec))
        {
            for (const auto& entry : std::filesystem::directory_iterator("C:/Program Files/dotnet/sdk", ec))
            {
                const auto cscDll = entry.path() / "Roslyn" / "bincore" / "csc.dll";
                if (std::filesystem::exists(cscDll, ec)) return cscDll;
            }
        }
#endif
        return {};
    }

    DotNetSdkStatus ScriptCompiler::detectDotNetEnvironment()
    {
        DotNetSdkStatus status;
        const auto fxr = DotNetHost::findHostFxrLibrary();
        status.hasRuntime = !fxr.empty();
        if (status.hasRuntime)
        {
            status.runtimeVersion = fxr.parent_path().filename().string();
        }
        status.hasRoslynCompiler = !findCSharpCompiler().empty();

        std::error_code ec;
        const std::filesystem::path sdkRoot = "C:/Program Files/dotnet/sdk";
        if (std::filesystem::is_directory(sdkRoot, ec))
        {
            for (const auto& entry : std::filesystem::directory_iterator(sdkRoot, ec))
            {
                if (entry.is_directory(ec))
                {
                    status.hasSdk = true;
                    status.sdkVersion = entry.path().filename().string();
                }
            }
        }

        if (status.hasSdk)
        {
            status.guidance = ".NET SDK " + status.sdkVersion + " ready for full IDE/CLI builds.";
        }
        else if (status.hasRoslynCompiler && status.hasRuntime)
        {
            status.guidance =
                "Runtime (.NET " + status.runtimeVersion + ") + Roslyn csc.exe ready. "
                "For full 'dotnet build' IDE support, install .NET 8/9/10 SDK from https://dotnet.microsoft.com/download";
        }
        else if (!status.hasRuntime)
        {
            status.guidance = "Missing .NET 8+ Runtime. Download from https://dotnet.microsoft.com/download";
        }
        return status;
    }

    ScriptCompileResult ScriptCompiler::compileScripts(
        const std::vector<std::filesystem::path>& sourceFiles,
        const std::filesystem::path& outputDll,
        const std::filesystem::path& horizonCoreDll,
        const std::vector<std::filesystem::path>& extraReferences,
        bool generatePortablePdb
    )
    {
        ScriptCompileResult result;
        if (sourceFiles.empty())
        {
            result.diagnostics = "No C# source files provided.";
            return result;
        }

        const std::filesystem::path csc = findCSharpCompiler();
        if (csc.empty())
        {
            result.diagnostics = "Could not locate Roslyn csc.exe compiler.";
            return result;
        }

        const std::filesystem::path sharedDir = DotNetHost::findDotNetSharedDir();
        if (sharedDir.empty())
        {
            result.diagnostics = "Could not locate .NET 8+ shared runtime directory.";
            return result;
        }

        std::error_code ec;
        if (outputDll.has_parent_path())
        {
            std::filesystem::create_directories(outputDll.parent_path(), ec);
        }

        const std::filesystem::path rspPath = outputDll.string() + ".rsp";
        {
            std::ofstream rsp(rspPath, std::ios::out | std::ios::trunc);
            if (!rsp.is_open())
            {
                result.diagnostics = "Could not create compiler response file.";
                return result;
            }

            rsp << "/target:library\n/nologo\n/nostdlib+\n/noconfig\n/nullable:disable\n";
            if (generatePortablePdb) rsp << "/debug:portable\n";
            else rsp << "/optimize+\n";
            rsp << "/out:\"" << outputDll.string() << "\"\n";

            const char* coreRefs[] = {
                "System.Private.CoreLib.dll", "System.Runtime.dll", "System.Collections.dll",
                "System.Console.dll", "System.Linq.dll", "System.Runtime.InteropServices.dll",
                "System.Runtime.Loader.dll", "System.Memory.dll", "System.Threading.dll", "netstandard.dll"
            };
            for (const char* ref : coreRefs)
            {
                const auto full = sharedDir / ref;
                if (std::filesystem::exists(full, ec)) rsp << "/reference:\"" << full.string() << "\"\n";
            }
            if (!horizonCoreDll.empty() && std::filesystem::exists(horizonCoreDll, ec))
            {
                rsp << "/reference:\"" << horizonCoreDll.string() << "\"\n";
            }
            for (const auto& extra : extraReferences)
            {
                if (std::filesystem::exists(extra, ec)) rsp << "/reference:\"" << extra.string() << "\"\n";
            }
            for (const auto& src : sourceFiles) rsp << "\"" << src.string() << "\"\n";
        }

        std::string cmd = "\"" + csc.string() + "\" @\"" + rspPath.string() + "\" 2>&1";
#ifdef _WIN32
        cmd = "\"" + cmd + "\"";
#endif

        int exitCode = -1;
        result.diagnostics = runProcessCapture(cmd, exitCode);
        result.parsedDiagnostics = parseDiagnostics(result.diagnostics);
        std::filesystem::remove(rspPath, ec);

        if (exitCode == 0 && std::filesystem::exists(outputDll, ec))
        {
            result.success = true;
            result.outputAssembly = outputDll.string();
        }
        else
        {
            result.success = false;
            if (result.diagnostics.empty())
            {
                result.diagnostics = "C# compilation failed with exit code " + std::to_string(exitCode);
            }
        }
        return result;
    }

    bool ScriptCompiler::createScriptTemplate(
        const std::filesystem::path& filePath,
        const std::string& className,
        const std::string& namespaceName,
        std::string* errorMessage,
        ScriptTemplateKind kind
    )
    {
        if (filePath.empty() || className.empty())
        {
            if (errorMessage) *errorMessage = "Script path or class name is empty.";
            return false;
        }
        std::error_code ec;
        if (filePath.has_parent_path()) std::filesystem::create_directories(filePath.parent_path(), ec);

        std::ofstream file(filePath, std::ios::out | std::ios::trunc);
        if (!file.is_open())
        {
            if (errorMessage) *errorMessage = "Could not create script file: " + filePath.string();
            return false;
        }

        file << "using Horizon.Core;\n\n";
        file << "namespace " << namespaceName << "\n{\n";
        file << "    public class " << className << " : GameBehaviour\n    {\n";

        if (kind == ScriptTemplateKind::Rotator)
        {
            file << "        [SerializeField] public float SpinSpeed = 90.0f;\n\n";
            file << "        public override void Update(float deltaTime)\n";
            file << "        {\n";
            file << "            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));\n";
            file << "        }\n";
        }
        else if (kind == ScriptTemplateKind::TriggerZone)
        {
            file << "        [SerializeField] public string TargetTag = \"player\";\n\n";
            file << "        public override void OnTriggerEnter(Entity other)\n";
            file << "        {\n";
            file << "            if (other.Tag == TargetTag)\n";
            file << "                Debug.Log($\"Triggered by {other.Name}\");\n";
            file << "        }\n";
        }
        else if (kind == ScriptTemplateKind::PlayerController)
        {
            file << "        [SerializeField] public float MoveSpeed = 7.0f;\n";
            file << "        [SerializeField] public float JumpForce = 8.4f;\n\n";
            file << "        public override void Update(float deltaTime)\n";
            file << "        {\n";
            file << "            Vec3 vel = Entity.Physics.Velocity;\n";
            file << "            if (Input.GetKey(KeyCode.W)) vel.Z = -MoveSpeed;\n";
            file << "            else if (Input.GetKey(KeyCode.S)) vel.Z = MoveSpeed;\n";
            file << "            else vel.Z *= 0.85f;\n";
            file << "            if (Input.GetKey(KeyCode.A)) vel.X = -MoveSpeed;\n";
            file << "            else if (Input.GetKey(KeyCode.D)) vel.X = MoveSpeed;\n";
            file << "            else vel.X *= 0.85f;\n";
            file << "            if (Input.GetKeyDown(KeyCode.Space) && Entity.Physics.IsGrounded)\n";
            file << "                vel.Y = JumpForce;\n";
            file << "            Entity.Physics.Velocity = vel;\n";
            file << "        }\n";
        }
        else
        {
            file << "        [SerializeField] public float Speed = 2.0f;\n\n";
            file << "        public override void Start()\n";
            file << "        {\n";
            file << "            Debug.Log(\"" << className << " started on \" + Entity.Name);\n";
            file << "        }\n\n";
            file << "        public override void Update(float deltaTime)\n";
            file << "        {\n";
            file << "            // Add gameplay logic here.\n";
            file << "        }\n";
        }

        file << "    }\n}\n";
        if (!file.good())
        {
            if (errorMessage) *errorMessage = "Failed writing script template.";
            return false;
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool ScriptCompiler::generateCsProj(
        const std::filesystem::path& outputPath,
        const std::string& projectName,
        const std::filesystem::path& horizonCoreDll,
        std::string* errorMessage
    )
    {
        std::error_code ec;
        if (outputPath.has_parent_path()) std::filesystem::create_directories(outputPath.parent_path(), ec);
        std::ofstream f(outputPath, std::ios::out | std::ios::trunc);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Could not create .csproj file.";
            return false;
        }

        f << "<Project Sdk=\"Microsoft.NET.Sdk\">\n";
        f << "  <PropertyGroup>\n";
        f << "    <TargetFramework>net8.0</TargetFramework>\n";
        f << "    <AssemblyName>" << projectName << ".Scripts</AssemblyName>\n";
        f << "    <Nullable>disable</Nullable>\n";
        f << "    <ImplicitUsings>disable</ImplicitUsings>\n";
        f << "  </PropertyGroup>\n";
        f << "  <ItemGroup>\n";
        f << "    <Reference Include=\"Horizon.Core\">\n";
        f << "      <HintPath>" << horizonCoreDll.string() << "</HintPath>\n";
        f << "    </Reference>\n";
        f << "  </ItemGroup>\n";
        f << "</Project>\n";

        if (errorMessage) errorMessage->clear();
        return true;
    }
}
