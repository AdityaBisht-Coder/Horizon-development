#include "horizon/Assets/AssetManager.hpp"

#include "horizon/Assets/ObjLoader.hpp"
#include "horizon/Core/Logger.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace horizon
{
    AssetManager::AssetManager()
    {
        registerBuiltInTextures();
    }

    AssetRegistry& AssetManager::getRegistry() noexcept { return registry; }
    const AssetRegistry& AssetManager::getRegistry() const noexcept { return registry; }

    void AssetManager::setProjectRoot(const std::filesystem::path& root)
    {
        projectRoot = root;
    }

    const std::filesystem::path& AssetManager::getProjectRoot() const noexcept
    {
        return projectRoot;
    }

    const std::vector<AssetLoadDiagnostic>& AssetManager::getDiagnostics() const noexcept
    {
        return diagnostics;
    }

    void AssetManager::clearDiagnostics()
    {
        diagnostics.clear();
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
            if (errorMessage) *errorMessage = "OBJ filepath is empty.";
            return nullptr;
        }

        std::filesystem::path resolved(filepath);
        std::string canonicalKey;

        if (!projectRoot.empty())
        {
            std::string migratedRel;
            std::string pathErr;
            if (PathResolver::resolveInProject(projectRoot, filepath, resolved, &migratedRel, &pathErr))
            {
                canonicalKey = migratedRel;
            }
            else
            {
                canonicalKey = PathResolver::normalizeSlashes(filepath);
            }
        }
        else
        {
            canonicalKey = PathResolver::normalizeSlashes(filepath);
        }

        const std::string key = "obj:" + canonicalKey;
        const auto it = meshes.find(key);
        if (it != meshes.end() && it->second)
        {
            if (errorMessage) errorMessage->clear();
            return it->second;
        }

        std::string err;
        std::shared_ptr<Mesh> mesh = ObjLoader::loadFromFile(resolved.string(), &err);
        if (!mesh)
        {
            diagnostics.push_back(AssetLoadDiagnostic{ key, filepath, err });
            if (errorMessage) *errorMessage = err;
            return nullptr;
        }

        meshes[key] = mesh;
        if (!projectRoot.empty() && PathResolver::isInsideDirectory(projectRoot, resolved))
        {
            if (AssetRecord* rec = registry.registerOrUpdate(projectRoot, resolved))
            {
                keyByGuid[rec->guid] = key;
            }
        }
        if (errorMessage) errorMessage->clear();
        return mesh;
    }

    std::shared_ptr<Mesh> AssetManager::getMesh(const std::string& key) const
    {
        const auto it = meshes.find(key);
        if (it != meshes.end()) return it->second;

        const auto gIt = keyByGuid.find(key);
        if (gIt != keyByGuid.end())
        {
            const auto mIt = meshes.find(gIt->second);
            if (mIt != meshes.end()) return mIt->second;
        }
        return nullptr;
    }

    bool AssetManager::hasMesh(const std::string& key) const
    {
        return getMesh(key) != nullptr;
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
            else ++it;
        }
        return removed;
    }

    std::size_t AssetManager::getLoadedMeshCount() const noexcept { return meshes.size(); }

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
        if (filepath.empty())
        {
            if (errorMessage) *errorMessage = "Texture filepath is empty.";
            return nullptr;
        }

        std::filesystem::path resolved(filepath);
        std::string canonicalKey;

        if (!alias.empty())
        {
            canonicalKey = PathResolver::normalizeSlashes(alias);
            if (!projectRoot.empty())
            {
                std::string migrated;
                if (!PathResolver::resolveInProject(projectRoot, filepath, resolved, &migrated, nullptr))
                {
                    resolved = std::filesystem::path(filepath);
                }
            }
        }
        else if (!projectRoot.empty())
        {
            std::string migrated;
            if (PathResolver::resolveInProject(projectRoot, filepath, resolved, &migrated, nullptr))
            {
                // Use full relative path so assets/a/stone.bmp and assets/b/stone.tga NEVER collide!
                canonicalKey = migrated;
            }
            else
            {
                canonicalKey = PathResolver::normalizeSlashes(filepath);
            }
        }
        else
        {
            canonicalKey = PathResolver::normalizeSlashes(filepath);
        }

        std::string err;
        auto tex = TextureLoader::loadFromFile(resolved.string(), &err);
        if (!tex)
        {
            diagnostics.push_back(AssetLoadDiagnostic{ canonicalKey, filepath, err });
            Logger::instance().error("Texture load failed '" + filepath + "': " + err);
            if (errorMessage) *errorMessage = err;
            return nullptr;
        }

        tex->name = canonicalKey;
        auto existing = textures.find(canonicalKey);
        if (existing != textures.end() && existing->second)
        {
            tex->generation = existing->second->generation + 1;
        }
        textures[canonicalKey] = tex;
        ++textureCacheVersion;

        if (!projectRoot.empty() && PathResolver::isInsideDirectory(projectRoot, resolved))
        {
            if (AssetRecord* rec = registry.registerOrUpdate(projectRoot, resolved))
            {
                keyByGuid[rec->guid] = canonicalKey;
            }
        }

        if (errorMessage) errorMessage->clear();
        return tex;
    }

    std::shared_ptr<TextureData> AssetManager::getTexture(const std::string& nameOrGuid) const
    {
        if (nameOrGuid.empty()) return nullptr;

        const auto it = textures.find(nameOrGuid);
        if (it != textures.end()) return it->second;

        const std::string norm = PathResolver::normalizeSlashes(nameOrGuid);
        const auto normIt = textures.find(norm);
        if (normIt != textures.end()) return normIt->second;

        const auto gIt = keyByGuid.find(nameOrGuid);
        if (gIt != keyByGuid.end())
        {
            const auto tIt = textures.find(gIt->second);
            if (tIt != textures.end()) return tIt->second;
        }
        return nullptr;
    }

    void AssetManager::registerTexture(const std::string& name, std::shared_ptr<TextureData> tex)
    {
        if (name.empty() || !tex || !tex->isValid()) return;
        const std::string key = PathResolver::normalizeSlashes(name);
        auto existing = textures.find(key);
        if (existing != textures.end() && existing->second)
        {
            tex->generation = existing->second->generation + 1;
        }
        tex->name = key;
        textures[key] = std::move(tex);
        ++textureCacheVersion;
    }

    bool AssetManager::removeTexture(const std::string& nameOrGuid)
    {
        std::string key = PathResolver::normalizeSlashes(nameOrGuid);
        const auto gIt = keyByGuid.find(nameOrGuid);
        if (gIt != keyByGuid.end())
        {
            key = gIt->second;
            keyByGuid.erase(gIt);
        }
        const bool erased = textures.erase(key) > 0;
        if (erased) ++textureCacheVersion;
        return erased;
    }

    std::vector<std::string> AssetManager::listTextureNames() const
    {
        std::vector<std::string> names;
        names.reserve(textures.size());
        for (const auto& [name, _] : textures) names.push_back(name);
        std::sort(names.begin(), names.end());
        return names;
    }

    std::size_t AssetManager::getLoadedTextureCount() const noexcept { return textures.size(); }
    std::uint64_t AssetManager::getTextureCacheVersion() const noexcept { return textureCacheVersion; }

    AssetScanReport AssetManager::importProjectAssets(const std::string& assetsSubDir)
    {
        diagnostics.clear();
        if (projectRoot.empty())
        {
            AssetScanReport empty;
            empty.warnings.push_back("No project root configured.");
            return empty;
        }

        AssetScanReport report = registry.scanDirectory(projectRoot, assetsSubDir);
        for (const auto& rec : registry.getAllRecords())
        {
            if (rec.missing)
            {
                diagnostics.push_back(AssetLoadDiagnostic{ rec.guid, rec.relativePath, "Asset file is missing on disk." });
                continue;
            }
            if (rec.type == AssetType::Texture)
            {
                std::string err;
                if (auto tex = loadTexture(rec.relativePath, rec.relativePath, &err))
                {
                    keyByGuid[rec.guid] = rec.relativePath;
                    tex->generation = std::max(tex->generation, rec.importGeneration);
                }
            }
            else if (rec.type == AssetType::Model)
            {
                std::string err;
                if (loadObjMesh(rec.relativePath, &err))
                {
                    keyByGuid[rec.guid] = "obj:" + rec.relativePath;
                }
            }
        }
        return report;
    }

    bool AssetManager::reimportAsset(const std::string& guidOrRelPath, std::string* errorMessage)
    {
        if (projectRoot.empty())
        {
            if (errorMessage) *errorMessage = "No project root configured.";
            return false;
        }

        AssetRecord* rec = registry.findMutableByGuid(guidOrRelPath);
        if (!rec) rec = registry.findMutableByRelativePath(guidOrRelPath);
        if (!rec)
        {
            if (errorMessage) *errorMessage = "Asset not found in registry: " + guidOrRelPath;
            return false;
        }

        std::filesystem::path resolved;
        if (!PathResolver::resolveInProject(projectRoot, rec->relativePath, resolved, nullptr, errorMessage))
        {
            rec->missing = true;
            return false;
        }

        std::error_code ec;
        if (!std::filesystem::exists(resolved, ec))
        {
            rec->missing = true;
            if (errorMessage) *errorMessage = "Asset file missing: " + rec->relativePath;
            diagnostics.push_back(AssetLoadDiagnostic{ rec->guid, rec->relativePath, "Missing during reimport." });
            return false;
        }

        const std::uint64_t prevGen = rec->importGeneration;
        registry.registerOrUpdate(projectRoot, resolved);
        rec = registry.findMutableByGuid(rec->guid);
        if (rec && rec->importGeneration == prevGen)
        {
            // Force generation bump on explicit manual reimport.
            ++rec->importGeneration;
        }

        if (rec->type == AssetType::Texture)
        {
            auto tex = TextureLoader::loadFromFile(resolved.string(), errorMessage);
            if (!tex) return false;
            tex->name = rec->relativePath;
            tex->generation = rec->importGeneration;
            textures[rec->relativePath] = tex;
            keyByGuid[rec->guid] = rec->relativePath;
            ++textureCacheVersion;
            Logger::instance().info("Reimported texture: " + rec->relativePath);
            return true;
        }
        if (rec->type == AssetType::Model)
        {
            auto mesh = ObjLoader::loadFromFile(resolved.string(), errorMessage);
            if (!mesh) return false;
            const std::string key = "obj:" + rec->relativePath;
            meshes[key] = mesh;
            keyByGuid[rec->guid] = key;
            Logger::instance().info("Reimported model: " + rec->relativePath);
            return true;
        }

        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::size_t AssetManager::reimportAllChanged()
    {
        std::size_t count = 0;
        if (projectRoot.empty()) return 0;
        for (const auto& rec : registry.getAllRecords())
        {
            if (registry.hasChangedOnDisk(projectRoot, rec))
            {
                std::string err;
                if (reimportAsset(rec.guid, &err)) ++count;
            }
        }
        return count;
    }

    void AssetManager::clear()
    {
        meshes.clear();
        textures.clear();
        keyByGuid.clear();
        diagnostics.clear();
        registry.clear();
        ++textureCacheVersion;
        registerBuiltInTextures();
    }
}
