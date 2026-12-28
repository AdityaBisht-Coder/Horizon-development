#include "horizon/Editor/EditorLayout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace horizon
{
    namespace
    {
        float safeFloat(float v, float fallback) noexcept
        {
            return std::isfinite(v) ? v : fallback;
        }
    }

    void EditorLayoutConfig::resetToDefaults() noexcept
    {
        *this = EditorLayoutConfig{};
    }

    void EditorLayoutConfig::sanitize() noexcept
    {
        formatVersion = kEditorLayoutFormatVersion;
        leftWidth = std::clamp(safeFloat(leftWidth, 270.0f), 180.0f, 520.0f);
        rightWidth = std::clamp(safeFloat(rightWidth, 320.0f), 240.0f, 560.0f);
        bottomHeight = std::clamp(safeFloat(bottomHeight, 210.0f), 120.0f, 460.0f);
        activeBottomTab = std::clamp(activeBottomTab, 0, 6);
        gridSnap = std::clamp(safeFloat(gridSnap, 0.5f), 0.05f, 10.0f);
        angleSnap = std::clamp(safeFloat(angleSnap, 15.0f), 1.0f, 90.0f);
        scaleSnap = std::clamp(safeFloat(scaleSnap, 0.1f), 0.01f, 2.0f);
        assetBrowserSortMode = std::clamp(assetBrowserSortMode, 0, 2);
    }

    void EditorLayoutConfig::clampToWindow(
        float windowW, float windowH,
        float& outLeftW, float& outRightW, float& outBottomH
    ) const noexcept
    {
        constexpr float kMinViewportW = 280.0f;
        constexpr float kMinViewportH = 160.0f;
        constexpr float kChromeH = 86.0f; // menu + toolbar + status bar

        const float bodyH = std::max(kMinViewportH, windowH - kChromeH);
        const float maxBottom = std::max(0.0f, bodyH - kMinViewportH);
        outBottomH = showBottomPanel ? std::clamp(safeFloat(bottomHeight, 210.0f), std::min(120.0f, maxBottom), std::min(maxBottom, bodyH * 0.52f)) : 0.0f;

        float l = showLeftPanel ? std::clamp(safeFloat(leftWidth, 270.0f), 180.0f, std::max(180.0f, windowW * 0.36f)) : 0.0f;
        float r = showRightPanel ? std::clamp(safeFloat(rightWidth, 320.0f), 240.0f, std::max(240.0f, windowW * 0.38f)) : 0.0f;

        if (l + r > windowW - kMinViewportW)
        {
            const float avail = std::max(0.0f, windowW - kMinViewportW);
            const float sum = std::max(1.0f, l + r);
            l = l * (avail / sum);
            r = r * (avail / sum);
        }

        outLeftW = l;
        outRightW = r;
    }

    bool EditorLayoutConfig::saveToFile(const std::filesystem::path& path, std::string* errorMessage) const
    {
        std::error_code ec;
        if (path.has_parent_path())
        {
            std::filesystem::create_directories(path.parent_path(), ec);
        }
        const std::filesystem::path tempPath = path.string() + ".tmp";
        {
            std::ofstream f(tempPath, std::ios::out | std::ios::trunc);
            if (!f.is_open())
            {
                if (errorMessage) *errorMessage = "Could not open layout temp file for writing: " + tempPath.string();
                return false;
            }
            f << "HORIZON_LAYOUT " << kEditorLayoutFormatVersion << "\n";
            f << "leftWidth " << leftWidth << "\n";
            f << "rightWidth " << rightWidth << "\n";
            f << "bottomHeight " << bottomHeight << "\n";
            f << "activeBottomTab " << activeBottomTab << "\n";
            f << "showLeft " << (showLeftPanel ? 1 : 0) << "\n";
            f << "showRight " << (showRightPanel ? 1 : 0) << "\n";
            f << "showBottom " << (showBottomPanel ? 1 : 0) << "\n";
            f << "snap " << (snapEnabled ? 1 : 0) << "\n";
            f << "gridSnap " << gridSnap << "\n";
            f << "angleSnap " << angleSnap << "\n";
            f << "scaleSnap " << scaleSnap << "\n";
            f << "assetGridView " << (assetBrowserGridView ? 1 : 0) << "\n";
            f << "assetSortMode " << assetBrowserSortMode << "\n";
            f.flush();
            if (!f.good())
            {
                std::filesystem::remove(tempPath, ec);
                if (errorMessage) *errorMessage = "Failed writing layout file: " + path.string();
                return false;
            }
        }
#ifdef _WIN32
        if (!MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            std::filesystem::remove(tempPath, ec);
            if (errorMessage) *errorMessage = "Could not finalize layout file: " + path.string();
            return false;
        }
#else
        if (std::rename(tempPath.string().c_str(), path.string().c_str()) != 0)
        {
            std::filesystem::remove(tempPath, ec);
            if (errorMessage) *errorMessage = "Could not finalize layout file: " + path.string();
            return false;
        }
#endif
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool EditorLayoutConfig::loadFromFile(const std::filesystem::path& path, std::string* errorMessage)
    {
        std::ifstream f(path);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Layout file not found: " + path.string();
            return false;
        }

        EditorLayoutConfig loaded;
        std::string line;
        bool parsedAny = false;
        while (std::getline(f, line))
        {
            if (line.empty()) continue;
            std::istringstream iss(line);
            std::string key;
            if (!(iss >> key)) continue;

            if (key == "HORIZON_LAYOUT")
            {
                int ver = 0;
                if (iss >> ver && ver > 0)
                {
                    loaded.formatVersion = ver;
                    parsedAny = true;
                }
            }
            else if (key == "leftWidth") { float v; if (iss >> v) { loaded.leftWidth = v; parsedAny = true; } }
            else if (key == "rightWidth") { float v; if (iss >> v) { loaded.rightWidth = v; parsedAny = true; } }
            else if (key == "bottomHeight") { float v; if (iss >> v) { loaded.bottomHeight = v; parsedAny = true; } }
            else if (key == "activeBottomTab") { int v; if (iss >> v) { loaded.activeBottomTab = v; parsedAny = true; } }
            else if (key == "showLeft") { int v; if (iss >> v) { loaded.showLeftPanel = (v != 0); parsedAny = true; } }
            else if (key == "showRight") { int v; if (iss >> v) { loaded.showRightPanel = (v != 0); parsedAny = true; } }
            else if (key == "showBottom") { int v; if (iss >> v) { loaded.showBottomPanel = (v != 0); parsedAny = true; } }
            else if (key == "snap") { int v; if (iss >> v) { loaded.snapEnabled = (v != 0); parsedAny = true; } }
            else if (key == "gridSnap") { float v; if (iss >> v) { loaded.gridSnap = v; parsedAny = true; } }
            else if (key == "angleSnap") { float v; if (iss >> v) { loaded.angleSnap = v; parsedAny = true; } }
            else if (key == "scaleSnap") { float v; if (iss >> v) { loaded.scaleSnap = v; parsedAny = true; } }
            else if (key == "assetGridView") { int v; if (iss >> v) { loaded.assetBrowserGridView = (v != 0); parsedAny = true; } }
            else if (key == "assetSortMode") { int v; if (iss >> v) { loaded.assetBrowserSortMode = v; parsedAny = true; } }
        }

        if (!parsedAny)
        {
            resetToDefaults();
            if (errorMessage) *errorMessage = "Corrupted or empty layout configuration; reverted to defaults.";
            return false;
        }

        loaded.sanitize();
        *this = loaded;
        return true;
    }
}
