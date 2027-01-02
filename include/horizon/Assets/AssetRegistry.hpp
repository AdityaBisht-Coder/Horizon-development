/**
 * @file AssetRegistry.hpp
 * @brief Asset Registry v2 (HORIZON_ASSET_REGISTRY 2) manifest, FNV-1a GUID records, and PathResolver.
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration AssetType declared in AssetRegistry.hpp.
    enum class AssetType
    {
        Unknown,
        Model,
        Texture,
        Audio,
        Scene,
        Prefab,
        Script,
        Material
    };

    std::string assetTypeToString(AssetType type);
    AssetType assetTypeFromExtension(const std::filesystem::path& path);

    inline constexpr int kAssetRegistryFormatVersion = 2;

    /// @brief Public struct AssetRecord declared in AssetRegistry.hpp.
    struct AssetRecord
    {
        std::string guid;
        std::string relativePath; // Forward-slash normalized path relative to project root
        AssetType type = AssetType::Unknown;
        std::uint64_t fileSize = 0;
        std::int64_t lastWriteTicks = 0;
        std::uint64_t contentHash = 0;
        std::uint64_t importGeneration = 1;
        bool missing = false;
        std::string importSettings;             // Serialized key=value; metadata (v0.34+)
        std::vector<std::string> dependencies;  // Referenced .bin / texture URIs (v0.34+)
    };

    /// @brief Public struct AssetScanReport declared in AssetRegistry.hpp.
    struct AssetScanReport
    {
        std::size_t discovered = 0;
        std::size_t added = 0;
        std::size_t updated = 0;
        std::size_t missing = 0;
        std::vector<std::string> unsupportedFiles;
        std::vector<std::string> warnings;
    };

    /// @brief Public class PathResolver declared in AssetRegistry.hpp.
    class PathResolver
    {
    public:
        static std::string normalizeSlashes(const std::filesystem::path& p);

        // Checks whether candidate path stays strictly inside projectRoot (prevents traversal).
        static bool isInsideDirectory(
            const std::filesystem::path& root,
            const std::filesystem::path& candidate
        );

        // Converts a project-relative or legacy absolute path into a verified resolved path.
        // If input is an absolute path located inside projectRoot, outMigratedRelative receives
        // its portable relative equivalent.
        static bool resolveInProject(
            const std::filesystem::path& projectRoot,
            const std::string& inputPath,
            std::filesystem::path& outResolved,
            std::string* outMigratedRelative = nullptr,
            std::string* errorMessage = nullptr
        );

        static std::string makeRelativeNormalized(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& fullPath
        );
    };

    /// @brief Public class AssetRegistry declared in AssetRegistry.hpp.
    class AssetRegistry
    {
    public:
        static std::string generateGuid(const std::string& seedPath);
        static std::uint64_t computeFileHash(const std::filesystem::path& path);

        bool save(const std::filesystem::path& registryPath, std::string* errorMessage = nullptr) const;
        bool load(const std::filesystem::path& registryPath, std::string* errorMessage = nullptr);

        AssetScanReport scanDirectory(
            const std::filesystem::path& projectRoot,
            const std::string& assetsSubDir = "assets"
        );

        AssetRecord* registerOrUpdate(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& fullFilePath
        );

        bool hasChangedOnDisk(
            const std::filesystem::path& projectRoot,
            const AssetRecord& record
        ) const;

        bool markMissingIfDeleted(const std::filesystem::path& projectRoot);

        // v0.34+: Stable GUID preservation across rename/move, dependencies, settings, duplicates.
        bool moveOrRenameAsset(
            const std::string& oldRelPath,
            const std::string& newRelPath,
            const std::filesystem::path& projectRoot
        );
        bool removeByGuid(const std::string& guid);
        void setDependencies(const std::string& guidOrRelPath, std::vector<std::string> deps);
        void setImportSettings(const std::string& guidOrRelPath, const std::string& settings);
        std::vector<std::vector<AssetRecord>> findDuplicatesByHash() const;
        std::vector<std::string> validateDependencies(
            const std::filesystem::path& projectRoot,
            const AssetRecord& record
        ) const;

        const AssetRecord* findByGuid(const std::string& guid) const;
        const AssetRecord* findByRelativePath(const std::string& relPath) const;
        AssetRecord* findMutableByGuid(const std::string& guid);
        AssetRecord* findMutableByRelativePath(const std::string& relPath);

        std::vector<AssetRecord> getAllRecords() const;
        std::vector<AssetRecord> getMissingRecords() const;
        std::size_t size() const noexcept;
        void clear();

    private:
        std::unordered_map<std::string, AssetRecord> recordsByGuid;
        std::unordered_map<std::string, std::string> guidByRelPath;
    };
}
