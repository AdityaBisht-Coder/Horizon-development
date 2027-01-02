/**
 * @file SceneStorage.hpp
 * @brief Scene file listing and storage path utilities.
 */
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public class SceneStorage declared in SceneStorage.hpp.
    class SceneStorage
    {
    public:
        // Uses Horizon's default user-data directory.
        SceneStorage();

        // Allows a custom directory, useful for testing.
        explicit SceneStorage(
            const std::filesystem::path& rootDirectory
        );

        // Root user-data directory.
        const std::filesystem::path& getRootDirectory() const noexcept;

        // Directory containing saved scenes.
        std::filesystem::path getScenesDirectory() const;

        // Creates required directories.
        bool ensureDirectories(
            std::string* errorMessage = nullptr
        ) const;

        // Finds all .hscene files.
        std::vector<std::filesystem::path> listScenes(
            std::string* errorMessage = nullptr
        ) const;

        // Converts a scene name into its full path.
        // Accepts a name with or without the .hscene extension.
        bool getScenePath(
            const std::string& sceneName,
            std::filesystem::path& outputPath,
            std::string* errorMessage = nullptr
        ) const;

        // Safely deletes a scene file inside the Scenes directory.
        bool deleteScene(
            const std::filesystem::path& scenePath,
            std::string* errorMessage = nullptr
        ) const;

    private:
        std::filesystem::path rootDirectory;
    };
}
