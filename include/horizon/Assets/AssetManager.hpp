#pragma once

#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    struct AssetLoadDiagnostic
    {
        std::string key;
        std::string path;
        std::string message;
    };

    class AssetManager
    {
    public:
        AssetManager();

        // Asset registry & project-aware pipeline (v0.31+).
        AssetRegistry& getRegistry() noexcept;
        const AssetRegistry& getRegistry() const noexcept;
        void setProjectRoot(const std::filesystem::path& root);
        const std::filesystem::path& getProjectRoot() const noexcept;

        // Scans project assets directory, updates registry GUIDs, and loads supported assets.
        AssetScanReport importProjectAssets(const std::string& assetsSubDir = "assets");

        // Reimports a single asset by GUID or project-relative path (bumping GPU generation).
        bool reimportAsset(const std::string& guidOrRelPath, std::string* errorMessage = nullptr);
        std::size_t reimportAllChanged();

        // Missing / failed asset diagnostics.
        const std::vector<AssetLoadDiagnostic>& getDiagnostics() const noexcept;
        void clearDiagnostics();

        // Mesh assets
        std::shared_ptr<Mesh> getOrCreatePrimitive(MeshType type);
        std::shared_ptr<Mesh> loadObjMesh(
            const std::string& filepath,
            std::string* errorMessage = nullptr
        );
        std::shared_ptr<Mesh> getMesh(const std::string& key) const;
        bool hasMesh(const std::string& key) const;
        void registerMesh(const std::string& key, std::shared_ptr<Mesh> mesh);
        std::vector<std::string> listMeshKeys() const;
        std::size_t unloadUnused();
        std::size_t getLoadedMeshCount() const noexcept;
        static std::string primitiveKey(MeshType type);

        // Texture assets (v0.27+ with v0.31 generation-based GPU invalidation)
        void registerBuiltInTextures();
        std::shared_ptr<TextureData> loadTexture(
            const std::string& filepath,
            const std::string& alias = {},
            std::string* errorMessage = nullptr
        );
        std::shared_ptr<TextureData> getTexture(const std::string& nameOrGuid) const;
        void registerTexture(const std::string& name, std::shared_ptr<TextureData> tex);
        bool removeTexture(const std::string& nameOrGuid);
        std::vector<std::string> listTextureNames() const;
        std::size_t getLoadedTextureCount() const noexcept;
        std::uint64_t getTextureCacheVersion() const noexcept;

        void clear();

    private:
        std::filesystem::path projectRoot;
        AssetRegistry registry;
        std::unordered_map<std::string, std::shared_ptr<Mesh>> meshes;
        std::unordered_map<std::string, std::shared_ptr<TextureData>> textures;
        std::unordered_map<std::string, std::string> keyByGuid;
        std::vector<AssetLoadDiagnostic> diagnostics;
        std::uint64_t textureCacheVersion = 1;
    };
}
