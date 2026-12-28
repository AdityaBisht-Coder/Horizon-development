#pragma once

#include <filesystem>
#include <string>

namespace horizon
{
    inline constexpr int kEditorLayoutFormatVersion = 1;

    struct EditorLayoutConfig
    {
        int formatVersion = kEditorLayoutFormatVersion;

        float leftWidth = 270.0f;
        float rightWidth = 320.0f;
        float bottomHeight = 210.0f;

        int activeBottomTab = 0;
        bool showLeftPanel = true;
        bool showRightPanel = true;
        bool showBottomPanel = true;

        bool snapEnabled = false;
        float gridSnap = 0.5f;
        float angleSnap = 15.0f;
        float scaleSnap = 0.1f;

        bool assetBrowserGridView = true;
        int assetBrowserSortMode = 0; // 0=Name, 1=Type, 2=Size

        void resetToDefaults() noexcept;
        void sanitize() noexcept;
        void clampToWindow(float windowW, float windowH, float& outLeftW, float& outRightW, float& outBottomH) const noexcept;

        bool saveToFile(const std::filesystem::path& path = "editor_layout.ini", std::string* errorMessage = nullptr) const;
        bool loadFromFile(const std::filesystem::path& path = "editor_layout.ini", std::string* errorMessage = nullptr);
    };
}
