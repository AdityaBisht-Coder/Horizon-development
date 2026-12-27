#include "horizon/Scripting/DotNetHost.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
using CharT = wchar_t;
#define HORIZON_DOTNET_STR(s) L##s
#else
#include <dlfcn.h>
using CharT = char;
#define HORIZON_DOTNET_STR(s) s
#endif

namespace horizon
{
    namespace
    {
        // Minimal standard Microsoft hostfxr / coreclr_delegates ABI (MIT).
        using HostFxrHandle = void*;

        enum HostFxrDelegateType : int
        {
            hdt_load_assembly_and_get_function_pointer = 5
        };

#ifdef _WIN32
        #define HOSTFXR_CALLTYPE __cdecl
        using FnHostFxrInitializeForRuntimeConfig = int (HOSTFXR_CALLTYPE*)(
            const wchar_t* runtimeConfigPath,
            const void* parameters,
            HostFxrHandle* outHostContextHandle
        );
        using FnHostFxrGetRuntimeDelegate = int (HOSTFXR_CALLTYPE*)(
            HostFxrHandle hostContextHandle,
            HostFxrDelegateType type,
            void** outDelegate
        );
        using FnHostFxrClose = int (HOSTFXR_CALLTYPE*)(HostFxrHandle hostContextHandle);
        using FnLoadAssemblyAndGetFunctionPointer = int (HOSTFXR_CALLTYPE*)(
            const wchar_t* assemblyPath,
            const wchar_t* typeName,
            const wchar_t* methodName,
            const wchar_t* delegateTypeName,
            void* reserved,
            void** outDelegate
        );
        const wchar_t* const kUnmanagedCallersOnly =
            reinterpret_cast<const wchar_t*>(-1);
#else
        using FnHostFxrInitializeForRuntimeConfig = int (*)(
            const char* runtimeConfigPath,
            const void* parameters,
            HostFxrHandle* outHostContextHandle
        );
        using FnHostFxrGetRuntimeDelegate = int (*)(
            HostFxrHandle hostContextHandle,
            HostFxrDelegateType type,
            void** outDelegate
        );
        using FnHostFxrClose = int (*)(HostFxrHandle hostContextHandle);
        using FnLoadAssemblyAndGetFunctionPointer = int (*)(
            const char* assemblyPath,
            const char* typeName,
            const char* methodName,
            const char* delegateTypeName,
            void* reserved,
            void** outDelegate
        );
        const char* const kUnmanagedCallersOnly =
            reinterpret_cast<const char*>(-1);
#endif

        void* loadNativeSymbol(void* module, const char* name)
        {
#ifdef _WIN32
            return reinterpret_cast<void*>(
                GetProcAddress(static_cast<HMODULE>(module), name)
            );
#else
            return dlsym(module, name);
#endif
        }

        // Process-wide CoreCLR host handle (CoreCLR initializes once per OS process).
        struct GlobalCoreClrState
        {
            void* module = nullptr;
            void* context = nullptr;
            void* loadFn = nullptr;
            std::string fxrPath;
            std::string version;
            bool ready = false;
        };

        GlobalCoreClrState& globalCoreClr()
        {
            static GlobalCoreClrState state;
            return state;
        }

        struct VersionTuple
        {
            int major = 0, minor = 0, patch = 0;
            std::filesystem::path dir;
        };

        VersionTuple parseVersionDir(const std::filesystem::path& dir)
        {
            VersionTuple v;
            v.dir = dir;
            const std::string name = dir.filename().string();
            char dot1 = 0, dot2 = 0;
            std::istringstream iss(name);
            iss >> v.major >> dot1 >> v.minor >> dot2 >> v.patch;
            return v;
        }

        std::vector<std::filesystem::path> candidateDotNetRoots()
        {
            std::vector<std::filesystem::path> roots;
#ifdef _MSC_VER
            char* envRoot = nullptr;
            size_t len = 0;
            if (_dupenv_s(&envRoot, &len, "DOTNET_ROOT") == 0 && envRoot != nullptr)
            {
                roots.emplace_back(envRoot);
                std::free(envRoot);
            }
#else
            if (const char* envRoot = std::getenv("DOTNET_ROOT"))
            {
                roots.emplace_back(envRoot);
            }
#endif
#ifdef _WIN32
            roots.emplace_back("C:/Program Files/dotnet");
            roots.emplace_back("C:/Program Files (x86)/dotnet");
#else
            roots.emplace_back("/usr/share/dotnet");
            roots.emplace_back("/usr/local/share/dotnet");
#endif
            return roots;
        }

        std::filesystem::path pickBestVersionDir(
            const std::filesystem::path& parentDir,
            const char* requiredFile = nullptr
        )
        {
            std::error_code ec;
            if (!std::filesystem::is_directory(parentDir, ec))
            {
                return {};
            }

            std::vector<VersionTuple> versions;
            for (const auto& entry : std::filesystem::directory_iterator(parentDir, ec))
            {
                if (!entry.is_directory(ec)) continue;
                if (requiredFile != nullptr &&
                    !std::filesystem::exists(entry.path() / requiredFile, ec))
                {
                    continue;
                }
                const auto vt = parseVersionDir(entry.path());
                if (vt.major >= 8)
                {
                    versions.push_back(vt);
                }
            }

            if (versions.empty()) return {};

            // Prefer .NET 8.x for maximum compatibility, otherwise highest available.
            std::sort(versions.begin(), versions.end(), [](const VersionTuple& a, const VersionTuple& b)
            {
                if (a.major != b.major) return a.major > b.major;
                if (a.minor != b.minor) return a.minor > b.minor;
                return a.patch > b.patch;
            });

            return versions.front().dir;
        }

        bool bindMethod(
            FnLoadAssemblyAndGetFunctionPointer loadFn,
            const std::filesystem::path& assemblyPath,
            const CharT* typeName,
            const CharT* methodName,
            void** outPtr,
            std::string* errorMessage
        )
        {
#ifdef _WIN32
            const std::wstring asmStr = assemblyPath.wstring();
            const int rc = loadFn(
                asmStr.c_str(),
                typeName,
                methodName,
                kUnmanagedCallersOnly,
                nullptr,
                outPtr
            );
#else
            const std::string asmStr = assemblyPath.string();
            const int rc = loadFn(
                asmStr.c_str(),
                typeName,
                methodName,
                kUnmanagedCallersOnly,
                nullptr,
                outPtr
            );
#endif
            if (rc != 0 || *outPtr == nullptr)
            {
                if (errorMessage != nullptr)
                {
                    std::ostringstream oss;
                    oss << "Failed to bind managed method (hr=0x" << std::hex << rc << ").";
                    *errorMessage = oss.str();
                }
                return false;
            }
            return true;
        }
    }

    std::filesystem::path DotNetHost::findHostFxrLibrary()
    {
#ifdef _WIN32
        constexpr const char* kLibName = "hostfxr.dll";
#elif defined(__APPLE__)
        constexpr const char* kLibName = "libhostfxr.dylib";
#else
        constexpr const char* kLibName = "libhostfxr.so";
#endif
        for (const auto& root : candidateDotNetRoots())
        {
            const auto best = pickBestVersionDir(root / "host" / "fxr", kLibName);
            if (!best.empty())
            {
                return best / kLibName;
            }
        }
        return {};
    }

    std::filesystem::path DotNetHost::findDotNetSharedDir()
    {
        for (const auto& root : candidateDotNetRoots())
        {
            const auto best = pickBestVersionDir(
                root / "shared" / "Microsoft.NETCore.App",
                "System.Runtime.dll"
            );
            if (!best.empty())
            {
                return best;
            }
        }
        return {};
    }

    DotNetHost::~DotNetHost()
    {
        // Note: CoreCLR hostfxr context is intentionally kept alive for process lifetime
        // because CoreCLR cannot be re-initialized after unloading in the same OS process.
        // Script assemblies are unloaded cleanly via collectible AssemblyLoadContext.
        initialized = false;
    }

    bool DotNetHost::initialize(
        const std::filesystem::path& runtimeConfigPath,
        const std::filesystem::path& runtimeAssemblyPath,
        std::string* errorMessage
    )
    {
        auto fail = [errorMessage](const std::string& msg)
        {
            if (errorMessage != nullptr) *errorMessage = msg;
            return false;
        };

        if (initialized)
        {
            return true;
        }

        std::error_code ec;
        if (!std::filesystem::exists(runtimeConfigPath, ec))
        {
            return fail("Missing .NET runtime config: " + runtimeConfigPath.string());
        }
        if (!std::filesystem::exists(runtimeAssemblyPath, ec))
        {
            return fail("Missing Horizon.Runtime assembly: " + runtimeAssemblyPath.string());
        }

        auto& g = globalCoreClr();
        if (!g.ready)
        {
            const std::filesystem::path fxr = findHostFxrLibrary();
            if (fxr.empty())
            {
                return fail("Could not locate .NET 8+ hostfxr library. Install the .NET 8+ Runtime.");
            }

#ifdef _WIN32
            g.module = LoadLibraryW(fxr.wstring().c_str());
#else
            g.module = dlopen(fxr.c_str(), RTLD_LAZY | RTLD_LOCAL);
#endif
            if (g.module == nullptr)
            {
                return fail("Failed to load hostfxr library: " + fxr.string());
            }

            auto initFn = reinterpret_cast<FnHostFxrInitializeForRuntimeConfig>(
                loadNativeSymbol(g.module, "hostfxr_initialize_for_runtime_config")
            );
            auto getDelegateFn = reinterpret_cast<FnHostFxrGetRuntimeDelegate>(
                loadNativeSymbol(g.module, "hostfxr_get_runtime_delegate")
            );
            auto closeFn = reinterpret_cast<FnHostFxrClose>(
                loadNativeSymbol(g.module, "hostfxr_close")
            );

            if (!initFn || !getDelegateFn || !closeFn)
            {
                return fail("hostfxr library is missing required entry points.");
            }

            HostFxrHandle ctx = nullptr;
#ifdef _WIN32
            const int rc = initFn(runtimeConfigPath.wstring().c_str(), nullptr, &ctx);
#else
            const int rc = initFn(runtimeConfigPath.string().c_str(), nullptr, &ctx);
#endif
            if (rc != 0 && rc != 1) // 0 = Success, 1 = Success_HostAlreadyInitialized
            {
                std::ostringstream oss;
                oss << "hostfxr_initialize_for_runtime_config failed (hr=0x"
                    << std::hex << rc << ").";
                return fail(oss.str());
            }
            if (ctx == nullptr)
            {
                return fail("hostfxr returned a null host context.");
            }

            void* loadDelegate = nullptr;
            const int delegateRc = getDelegateFn(
                ctx,
                hdt_load_assembly_and_get_function_pointer,
                &loadDelegate
            );
            closeFn(ctx);

            if (delegateRc != 0 || loadDelegate == nullptr)
            {
                std::ostringstream oss;
                oss << "Failed to acquire load_assembly_and_get_function_pointer (hr=0x"
                    << std::hex << delegateRc << ").";
                return fail(oss.str());
            }

            g.context = ctx;
            g.loadFn = loadDelegate;
            g.fxrPath = fxr.string();
            g.version = fxr.parent_path().filename().string();
            g.ready = true;
        }

        hostFxrModule = g.module;
        hostContext = g.context;
        loadAssemblyAndGetFnPtr = g.loadFn;
        hostFxrPath = g.fxrPath;
        dotNetVersion = g.version;

        auto loadFn = reinterpret_cast<FnLoadAssemblyAndGetFunctionPointer>(loadAssemblyAndGetFnPtr);
        const CharT* kType = HORIZON_DOTNET_STR("Horizon.Runtime.ScriptHost, Horizon.Runtime");

        bool ok = true;
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("Initialize"), reinterpret_cast<void**>(&functions.initialize), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("LoadScriptAssembly"), reinterpret_cast<void**>(&functions.loadScriptAssembly), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("UnloadScriptAssembly"), reinterpret_cast<void**>(&functions.unloadScriptAssembly), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetScriptTypeCount"), reinterpret_cast<void**>(&functions.getScriptTypeCount), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetScriptTypeName"), reinterpret_cast<void**>(&functions.getScriptTypeName), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("CreateInstance"), reinterpret_cast<void**>(&functions.createInstance), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("DestroyInstance"), reinterpret_cast<void**>(&functions.destroyInstance), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeAwake"), reinterpret_cast<void**>(&functions.invokeAwake), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeStart"), reinterpret_cast<void**>(&functions.invokeStart), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeUpdate"), reinterpret_cast<void**>(&functions.invokeUpdate), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeFixedUpdate"), reinterpret_cast<void**>(&functions.invokeFixedUpdate), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeOnCollision"), reinterpret_cast<void**>(&functions.invokeOnCollision), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeOnTrigger"), reinterpret_cast<void**>(&functions.invokeOnTrigger), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("InvokeOnDestroy"), reinterpret_cast<void**>(&functions.invokeOnDestroy), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldCount"), reinterpret_cast<void**>(&functions.getFieldCount), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldInfo"), reinterpret_cast<void**>(&functions.getFieldInfo), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldFloat"), reinterpret_cast<void**>(&functions.getFieldFloat), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("SetFieldFloat"), reinterpret_cast<void**>(&functions.setFieldFloat), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldInt"), reinterpret_cast<void**>(&functions.getFieldInt), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("SetFieldInt"), reinterpret_cast<void**>(&functions.setFieldInt), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldBool"), reinterpret_cast<void**>(&functions.getFieldBool), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("SetFieldBool"), reinterpret_cast<void**>(&functions.setFieldBool), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldString"), reinterpret_cast<void**>(&functions.getFieldString), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("SetFieldString"), reinterpret_cast<void**>(&functions.setFieldString), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetFieldVec3"), reinterpret_cast<void**>(&functions.getFieldVec3), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("SetFieldVec3"), reinterpret_cast<void**>(&functions.setFieldVec3), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetLastError"), reinterpret_cast<void**>(&functions.getLastError), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetExceptionCount"), reinterpret_cast<void**>(&functions.getExceptionCount), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("ClearLastError"), reinterpret_cast<void**>(&functions.clearLastError), errorMessage);
        ok = ok && bindMethod(loadFn, runtimeAssemblyPath, kType, HORIZON_DOTNET_STR("GetRuntimeVersion"), reinterpret_cast<void**>(&functions.getRuntimeVersion), errorMessage);

        if (!ok)
        {
            return false;
        }

        if (errorMessage != nullptr) errorMessage->clear();
        initialized = true;
        return true;
    }

    bool DotNetHost::isInitialized() const noexcept { return initialized; }
    const std::string& DotNetHost::getHostFxrPath() const noexcept { return hostFxrPath; }
    const std::string& DotNetHost::getDotNetVersion() const noexcept { return dotNetVersion; }
    ManagedHostFunctions& DotNetHost::getFunctions() noexcept { return functions; }
    const ManagedHostFunctions& DotNetHost::getFunctions() const noexcept { return functions; }
}
