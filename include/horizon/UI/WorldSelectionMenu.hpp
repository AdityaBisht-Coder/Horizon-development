/**
 * @file WorldSelectionMenu.hpp
 * @brief Playable world/map selection and pause menu UI helpers.
 */
#pragma once

#include "horizon/Renderer/Texture.hpp"
#include "horizon/WorldGen/MapRegistry.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace horizon::ui
{
    /// @brief Public enumeration WorldMenuAction declared in WorldSelectionMenu.hpp.
    enum class WorldMenuAction : std::uint8_t
    {
        None = 0,
        PlaySelected = 1,
        BackOrQuit = 2
    };

    /// @brief Public enumeration PauseMenuAction declared in WorldSelectionMenu.hpp.
    enum class PauseMenuAction : std::uint8_t
    {
        None = 0,
        Resume = 1,
        OpenWorldSelection = 2,
        Quit = 3
    };

    // Polished Horizon Studio-themed World Selection Menu & Pause overlay (Dear ImGui).
    // Lazily loads lightweight 2D PNG preview thumbnails only; never loads 3D map geometry.
    /// @brief Public class WorldSelectionMenu declared in WorldSelectionMenu.hpp.
    class WorldSelectionMenu
    {
    public:
        WorldSelectionMenu() = default;
        ~WorldSelectionMenu();

        WorldSelectionMenu(const WorldSelectionMenu&) = delete;
        WorldSelectionMenu& operator=(const WorldSelectionMenu&) = delete;

        void initialize(const worldgen::MapRegistry& registry);
        void destroy();

        void setSelectedMapId(const std::string& id);
        [[nodiscard]] const std::string& getSelectedMapId() const noexcept { return selectedMapId; }

        void setError(const std::string& msg) { errorMessage = msg; }
        void clearError() noexcept { errorMessage.clear(); }
        [[nodiscard]] const std::string& getError() const noexcept { return errorMessage; }

        void setLoading(bool loading, const std::string& label = {}) noexcept
        {
            isLoading = loading;
            loadingLabel = label;
        }

        // Renders full-screen World Selection Menu inside an active ImGui frame.
        // Returns PlaySelected when the user clicks PLAY on an available map (or double-clicks / presses Enter).
        WorldMenuAction render(
            const worldgen::MapRegistry& registry,
            float viewportWidth,
            float viewportHeight,
            std::string& outSelectedMapId
        );

        // Renders compact Horizon-themed pause overlay when pressing Esc during gameplay.
        PauseMenuAction renderPauseOverlay(
            const std::string& activeMapDisplayName,
            float viewportWidth,
            float viewportHeight
        );

    private:
        struct PreviewEntry
        {
            std::unique_ptr<GpuTexture> texture;
            bool loadAttempted = false;
            int width = 0;
            int height = 0;
        };

        unsigned int getOrLoadPreviewTexture(const worldgen::MapDefinition& def, int& outW, int& outH);

        std::string selectedMapId;
        std::string errorMessage;
        bool isLoading = false;
        std::string loadingLabel;
        std::unordered_map<std::string, PreviewEntry> previewCache;
    };
}
