#pragma once

#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    class AssetManager
    {
    public:
        AssetManager();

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

        // Texture assets (v0.27+)
        void registerBuiltInTextures();
        std::shared_ptr<TextureData> loadTexture(
            const std::string& filepath,
            const std::string& alias = {},
            std::string* errorMessage = nullptr
        );
        std::shared_ptr<TextureData> getTexture(const std::string& name) const;
        void registerTexture(const std::string& name, std::shared_ptr<TextureData> tex);
        std::vector<std::string> listTextureNames() const;
        std::size_t getLoadedTextureCount() const noexcept;

        void clear();

    private:
        std::unordered_map<std::string, std::shared_ptr<Mesh>> meshes;
        std::unordered_map<std::string, std::shared_ptr<TextureData>> textures;
    };
}
