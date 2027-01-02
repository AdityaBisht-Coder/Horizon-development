/**
 * @file Version.hpp
 * @brief Engine version, scene format, and C scripting ABI constants.
 */
#pragma once

#include <cstdint>

namespace horizon
{
    /// @brief Major engine version number.
    inline constexpr int kVersionMajor = 0;
    /// @brief Minor engine version number.
    inline constexpr int kVersionMinor = 39;
    /// @brief Patch engine version number.
    inline constexpr int kVersionPatch = 2;

    /// @brief Semantic version string for the current build.
    inline constexpr const char* kVersionString = "0.39.2";
    /// @brief Canonical engine product name.
    inline constexpr const char* kEngineName = "Horizon Engine";
    /// @brief Display title combining engine name and version.
    inline constexpr const char* kEngineTitle = "Horizon Engine 0.39.2";
    /// @brief Short product tagline.
    inline constexpr const char* kEngineTagline = "Lightweight C++20 & C# 3D Game Engine";

    /// @brief Legacy readable scene format version (<c>HORIZON_SCENE 1</c>).
    inline constexpr int kSceneFormatVersionLegacy = 1;
    /// @brief Current scene serialization format version (<c>HORIZON_SCENE 2</c>).
    inline constexpr int kSceneFormatVersion = 2;

    /// @brief Stable native-to-managed C scripting ABI contract version.
    inline constexpr std::uint32_t kScriptingAbiVersion = 4;

    /// @brief Returns the engine semantic version string.
    /// @return Null-terminated version string (e.g. <c>"0.39.2"</c>).
    [[nodiscard]] inline constexpr const char* getEngineVersion() noexcept
    {
        return kVersionString;
    }

    /// @brief Returns the display title containing the engine name and version.
    /// @return Null-terminated engine title string.
    [[nodiscard]] inline constexpr const char* getEngineTitle() noexcept
    {
        return kEngineTitle;
    }
}
