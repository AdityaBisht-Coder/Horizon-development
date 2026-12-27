#pragma once

#include "horizon/Scripting/ScriptInterop.hpp"

#include <filesystem>
#include <string>

namespace horizon
{
    class DotNetHost
    {
    public:
        DotNetHost() = default;
        ~DotNetHost();

        DotNetHost(const DotNetHost&) = delete;
        DotNetHost& operator=(const DotNetHost&) = delete;

        bool initialize(
            const std::filesystem::path& runtimeConfigPath,
            const std::filesystem::path& runtimeAssemblyPath,
            std::string* errorMessage = nullptr
        );

        bool isInitialized() const noexcept;
        const std::string& getHostFxrPath() const noexcept;
        const std::string& getDotNetVersion() const noexcept;

        ManagedHostFunctions& getFunctions() noexcept;
        const ManagedHostFunctions& getFunctions() const noexcept;

        static std::filesystem::path findHostFxrLibrary();
        static std::filesystem::path findDotNetSharedDir();

    private:
        void* hostFxrModule = nullptr;
        void* hostContext = nullptr;
        void* loadAssemblyAndGetFnPtr = nullptr;

        ManagedHostFunctions functions{};
        bool initialized = false;
        std::string hostFxrPath;
        std::string dotNetVersion;
    };
}
