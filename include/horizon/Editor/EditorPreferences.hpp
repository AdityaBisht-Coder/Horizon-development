/**
 * @file EditorPreferences.hpp
 * @brief Persistent editor preferences and recent project history.
 */
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    inline constexpr int kEditorPreferencesFormatVersion = 1;
    inline constexpr std::size_t kMaxRecentProjects = 10;

    /// @brief Public struct RecentProjectEntry declared in EditorPreferences.hpp.
    struct RecentProjectEntry
    {
        std::string name;
        std::string hprojPath;
        std::string lastOpenedUtc;
    };

    /// @brief Public struct EditorPreferences declared in EditorPreferences.hpp.
    struct EditorPreferences
    {
        int formatVersion = kEditorPreferencesFormatVersion;
        bool showWelcomeOnStartup = true;
        std::string defaultProjectDir;
        std::vector<RecentProjectEntry> recentProjects;

        // v0.36+: persisted performance preset & custom graphics overrides.
        int preferredQualityPreset = 2; // QualityPreset::Medium
        float customRenderScale = 1.0f;
        int customShadowMapSize = 1024;
        bool customEnablePBR = true;
        bool customEnableShadows = true;
        bool customEnableSkybox = true;
        bool customEnableBloom = false;
        int customMaxPointLights = 4;
        int profilerHistoryLength = 180;

        // Returns the platform default projects directory (never hardcoded to a specific user).
        static std::filesystem::path computeDefaultProjectDir();
        // Returns the user preferences file path (%LOCALAPPDATA%\HorizonEngine\preferences.ini on Windows).
        static std::filesystem::path getDefaultPreferencesPath();
        // Current UTC timestamp formatted as YYYY-MM-DD HH:MM UTC.
        static std::string currentUtcTimestamp();

        void addOrTouchRecentProject(const std::string& name, const std::filesystem::path& hprojPath);
        void removeRecentProject(const std::string& hprojPath);
        void ensureDefaultProjectDir();
        void sanitize();

        bool saveToFile(const std::filesystem::path& path = getDefaultPreferencesPath(), std::string* errorMessage = nullptr) const;
        bool loadFromFile(const std::filesystem::path& path = getDefaultPreferencesPath(), std::string* errorMessage = nullptr);
    };
}
