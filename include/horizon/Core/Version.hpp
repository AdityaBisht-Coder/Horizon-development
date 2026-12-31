#pragma once

#include <cstdint>

namespace horizon
{
    inline constexpr int kVersionMajor = 0;
    inline constexpr int kVersionMinor = 39;
    inline constexpr int kVersionPatch = 2;

    inline constexpr const char* kVersionString = "0.39.2";
    inline constexpr const char* kEngineName = "Horizon Engine";
    inline constexpr const char* kEngineTitle = "Horizon Engine 0.39.2";
    inline constexpr const char* kEngineTagline = "Lightweight C++20 & C# 3D Game Engine";

    inline constexpr int kSceneFormatVersionLegacy = 1;
    inline constexpr int kSceneFormatVersion = 2;

    inline constexpr std::uint32_t kScriptingAbiVersion = 4;

    [[nodiscard]] inline constexpr const char* getEngineVersion() noexcept
    {
        return kVersionString;
    }

    [[nodiscard]] inline constexpr const char* getEngineTitle() noexcept
    {
        return kEngineTitle;
    }
}
