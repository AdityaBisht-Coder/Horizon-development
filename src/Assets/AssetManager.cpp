#include "horizon/Assets/AssetManager.hpp"

#include "horizon/Assets/ObjLoader.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace horizon
{
    AssetManager::AssetManager()
    {
        registerBuiltInTextures();
    }

    std::string AssetManager::primitiveKey(MeshType type)
    {
        return "primitive:" + meshTypeToString(type);
    }

    std::shared_ptr<Mesh> AssetManager::getOrCreatePrimitive(MeshType type)
    {
        if (type == MeshType::None || type == MeshType::CustomObj)
        {
            return nullptr;
        }

        const std::string key = primitiveKey(type);
        const auto it = meshes.find(key);
        if (it != meshes.end() && it->second)
        {
            return it->second;
        }

        std::shared_ptr<Mesh> mesh = Mesh::createPrimitive(type);
        if (mesh)
        {
            meshes[key] = mesh;
        }
        return mesh;
    }

    std::shared_ptr<Mesh> AssetManager::loadObjMesh(
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        if (filepath.empty())
        {
            if (errorMessage != nullptr) *errorMessage = "OBJ filepath is empty.";
            return nullptr;
        }

        const std::string key = "obj:" + filepath;
        const auto it = meshes.find(key);
        if (it != meshes.end() && it->second)
        {
            if (errorMessage != nullptr) errorMessage->clear();
            return it->second;
        }

        std::shared_ptr<Mesh> mesh = ObjLoader::loadFromFile(filepath, errorMessage);
        if (mesh)
        {
            meshes[key] = mesh;
        }
        return mesh;
    }

    std::shared_ptr<Mesh> AssetManager::getMesh(const std::string& key) const
    {
        const auto it = meshes.find(key);
        return it != meshes.end() ? it->second : nullptr;
    }

    bool AssetManager::hasMesh(const std::string& key) const
    {
        return meshes.find(key) != meshes.end();
    }

    void AssetManager::registerMesh(const std::string& key, std::shared_ptr<Mesh> mesh)
    {
        if (!key.empty() && mesh) meshes[key] = std::move(mesh);
    }

    std::vector<std::string> AssetManager::listMeshKeys() const
    {
        std::vector<std::string> keys;
        keys.reserve(meshes.size());
        for (const auto& [key, _] : meshes) keys.push_back(key);
        std::sort(keys.begin(), keys.end());
        return keys;
    }

    std::size_t AssetManager::unloadUnused()
    {
        std::size_t removed = 0;
        for (auto it = meshes.begin(); it != meshes.end();)
        {
            if (!it->second || it->second.use_count() == 1)
            {
                it = meshes.erase(it);
                ++removed;
            }
            else
            {
                ++it;
            }
        }
        return removed;
    }

    std::size_t AssetManager::getLoadedMeshCount() const noexcept
    {
        return meshes.size();
    }

    void AssetManager::registerBuiltInTextures()
    {
        registerTexture("white", TextureLoader::createSolid("white", 255, 255, 255, 255));
        registerTexture("checker", TextureLoader::createChecker("checker", 128, 8));
        registerTexture("grid", TextureLoader::createGrid("grid", 128));
        registerTexture("metal_brushed", TextureLoader::createMetalBrushed("metal_brushed", 128));
        registerTexture("stone", TextureLoader::createStone("stone", 128));
        registerTexture("flat_normal", TextureLoader::createFlatNormal("flat_normal"));
    }

    std::shared_ptr<TextureData> AssetManager::loadTexture(
        const std::string& filepath,
        const std::string& alias,
        std::string* errorMessage
    )
    {
        const std::string key = alias.empty()
            ? std::filesystem::path(filepath).stem().string()
            : alias;

        auto it = textures.find(key);
        if (it != textures.end() && it->second)
        {
            if (errorMessage) errorMessage->clear();
            return it->second;
        }

        auto tex = TextureLoader::loadFromFile(filepath, errorMessage);
        if (tex)
        {
            tex->name = key;
            textures[key] = tex;
        }
        return tex;
    }

    std::shared_ptr<TextureData> AssetManager::getTexture(const std::string& name) const
    {
        const auto it = textures.find(name);
        return it != textures.end() ? it->second : nullptr;
    }

    void AssetManager::registerTexture(const std::string& name, std::shared_ptr<TextureData> tex)
    {
        if (!name.empty() && tex && tex->isValid())
        {
            textures[name] = std::move(tex);
        }
    }

    std::vector<std::string> AssetManager::listTextureNames() const
    {
        std::vector<std::string> names;
        names.reserve(textures.size());
        for (const auto& [name, _] : textures) names.push_back(name);
        std::sort(names.begin(), names.end());
        return names;
    }

    std::size_t AssetManager::getLoadedTextureCount() const noexcept
    {
        return textures.size();
    }

    void AssetManager::clear()
    {
        meshes.clear();
        textures.clear();
        registerBuiltInTextures();
    }
}
