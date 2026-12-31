#include "horizon/Assets/AssetManager.hpp"

#include "horizon/Assets/GltfLoader.hpp"
#include "horizon/Assets/ObjLoader.hpp"
#include "horizon/Core/Logger.hpp"
#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <utility>

namespace horizon
{
    namespace
    {
        std::string guessImageExtension(const std::string& mime, const std::vector<std::uint8_t>& raw)
        {
            std::string m = mime;
            std::transform(m.begin(), m.end(), m.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            if (m == "image/png") return ".png";
            if (m == "image/jpeg" || m == "image/jpg") return ".jpg";
            if (m == "image/bmp" || m == "image/x-bmp" || m == "image/x-ms-bmp") return ".bmp";
            if (m == "image/tga" || m == "image/x-tga") return ".tga";
            if (raw.size() >= 8 && raw[0] == 0x89 && raw[1] == 'P' && raw[2] == 'N' && raw[3] == 'G') return ".png";
            if (raw.size() >= 3 && raw[0] == 0xFF && raw[1] == 0xD8 && raw[2] == 0xFF) return ".jpg";
            if (raw.size() >= 2 && raw[0] == 'B' && raw[1] == 'M') return ".bmp";
            return ".png";
        }

        std::string sanitizeStemForFile(const std::string& stem)
        {
            std::string out;
            out.reserve(stem.size());
            for (unsigned char c : stem)
            {
                if (std::isalnum(c) || c == '_' || c == '-') out.push_back(static_cast<char>(c));
                else out.push_back('_');
            }
            return out.empty() ? "model" : out;
        }

        void writeBytesIfChanged(const std::filesystem::path& target, const std::vector<std::uint8_t>& bytes)
        {
            std::error_code ec;
            if (std::filesystem::exists(target, ec) &&
                std::filesystem::file_size(target, ec) == bytes.size())
            {
                return;
            }
            if (target.has_parent_path()) std::filesystem::create_directories(target.parent_path(), ec);
            const std::filesystem::path tmp = target.string() + ".tmp";
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                if (!out.is_open()) return;
                out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                out.flush();
                if (!out.good()) return;
            }
            std::filesystem::rename(tmp, target, ec);
            if (ec)
            {
                std::filesystem::remove(target, ec);
                ec.clear();
                std::filesystem::rename(tmp, target, ec);
                if (ec) std::filesystem::remove(tmp, ec);
            }
        }

        std::shared_ptr<TextureData> extractChannelTexture(
            const TextureData& src,
            int channelIndex,
            const std::string& outName,
            bool invert = false
        )
        {
            if (!src.isValid() || channelIndex < 0 || channelIndex > 3) return nullptr;
            auto out = std::make_shared<TextureData>();
            out->name = outName;
            out->width = src.width;
            out->height = src.height;
            out->channels = 1;
            out->pixels.resize(src.pixels.size());
            const std::size_t count = static_cast<std::size_t>(src.width) * static_cast<std::size_t>(src.height);
            for (std::size_t i = 0; i < count; ++i)
            {
                const std::uint8_t raw = src.pixels[i * 4u + static_cast<std::size_t>(channelIndex)];
                const std::uint8_t v = invert ? static_cast<std::uint8_t>(255u - raw) : raw;
                out->pixels[i * 4u + 0u] = v;
                out->pixels[i * 4u + 1u] = v;
                out->pixels[i * 4u + 2u] = v;
                out->pixels[i * 4u + 3u] = 255;
            }
            return out;
        }
    }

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

    bool AssetManager::loadGltfScene(
        const std::string& filepath,
        GltfImportData& outData,
        std::string* errorMessage
    )
    {
        outData = GltfImportData{};
        if (filepath.empty())
        {
            if (errorMessage) *errorMessage = "glTF/GLB filepath is empty.";
            return false;
        }

        std::filesystem::path resolved(filepath);
        std::string canonicalKey;
        if (!projectRoot.empty())
        {
            std::string migratedRel;
            if (PathResolver::resolveInProject(projectRoot, filepath, resolved, &migratedRel, nullptr))
                canonicalKey = migratedRel;
            else
                canonicalKey = PathResolver::normalizeSlashes(filepath);
        }
        else
        {
            canonicalKey = PathResolver::normalizeSlashes(filepath);
        }

        std::string err;
        if (!GltfLoader::loadScene(resolved.string(), outData, &err, canonicalKey))
        {
            diagnostics.push_back(AssetLoadDiagnostic{ "model:" + canonicalKey, filepath, err });
            if (errorMessage) *errorMessage = err;
            return false;
        }

        const std::string key = "obj:" + canonicalKey;
        if (outData.combinedMesh)
        {
            meshes[key] = outData.combinedMesh;
        }

        // Register every node sub-mesh under its deterministic #node:<idx> key
        // so scene reload restores individual meshes without duplicating geometry.
        for (std::size_t i = 0; i < outData.nodes.size(); ++i)
        {
            if (outData.nodes[i].mesh)
            {
                meshes["obj:" + canonicalKey + "#node:" + std::to_string(i)] = outData.nodes[i].mesh;
            }
        }

        // Register embedded / extracted textures so rendering AND save->close->reopen work seamlessly!
        const std::string safeStem = sanitizeStemForFile(resolved.stem().string());
        std::vector<std::string> imageKeys(outData.images.size());
        std::size_t registeredTexCount = 0;

        for (std::size_t im = 0; im < outData.images.size(); ++im)
        {
            const auto& img = outData.images[im];
            if (!img.decoded)
            {
                if (!img.error.empty())
                {
                    diagnostics.push_back(AssetLoadDiagnostic{ "gltf_img:" + canonicalKey, filepath, img.error });
                    Logger::instance().error(img.error);
                }
                continue;
            }

            std::string texKey;
            if (!projectRoot.empty() && !img.rawBytes.empty())
            {
                const std::string ext = guessImageExtension(img.mimeType, img.rawBytes);
                const std::string relPath = "assets/imported/" + safeStem + "_img" + std::to_string(im) + ext;
                const std::filesystem::path absPath = projectRoot / relPath;
                writeBytesIfChanged(absPath, img.rawBytes);
                texKey = PathResolver::normalizeSlashes(relPath);
                img.decoded->sourcePath = absPath.string();
                registerTexture(texKey, img.decoded);
                if (AssetRecord* trec = registry.registerOrUpdate(projectRoot, absPath))
                {
                    keyByGuid[trec->guid] = texKey;
                }
            }
            else if (!projectRoot.empty() && !img.uri.empty())
            {
                const std::filesystem::path extAbs = (resolved.parent_path() / img.uri).lexically_normal();
                if (PathResolver::isInsideDirectory(projectRoot, extAbs))
                {
                    texKey = PathResolver::makeRelativeNormalized(projectRoot, extAbs);
                    registerTexture(texKey, img.decoded);
                    if (AssetRecord* trec = registry.registerOrUpdate(projectRoot, extAbs))
                    {
                        keyByGuid[trec->guid] = texKey;
                    }
                }
                else
                {
                    texKey = "embedded:" + canonicalKey + "#img:" + std::to_string(im);
                    registerTexture(texKey, img.decoded);
                }
            }
            else
            {
                texKey = "embedded:" + canonicalKey + "#img:" + std::to_string(im);
                registerTexture(texKey, img.decoded);
            }

            imageKeys[im] = texKey;
            ++registeredTexCount;
        }

        // Map extracted texture keys onto every imported child material (including MR G/B channel split).
        for (auto& node : outData.nodes)
        {
            auto& mat = node.material;
            if (mat.baseColorImageIndex >= 0 && static_cast<std::size_t>(mat.baseColorImageIndex) < imageKeys.size())
            {
                mat.resolvedAlbedoKey = imageKeys[static_cast<std::size_t>(mat.baseColorImageIndex)];
            }
            if (mat.normalImageIndex >= 0 && static_cast<std::size_t>(mat.normalImageIndex) < imageKeys.size())
            {
                mat.resolvedNormalKey = imageKeys[static_cast<std::size_t>(mat.normalImageIndex)];
            }
            if (mat.metallicRoughnessImageIndex >= 0 && static_cast<std::size_t>(mat.metallicRoughnessImageIndex) < imageKeys.size())
            {
                const std::string& baseKey = imageKeys[static_cast<std::size_t>(mat.metallicRoughnessImageIndex)];
                if (!baseKey.empty())
                {
                    const auto srcTex = outData.images[static_cast<std::size_t>(mat.metallicRoughnessImageIndex)].decoded;
                    if (srcTex && srcTex->isValid())
                    {
                        const std::string roughKey = baseKey + "#rough";
                        const std::string metalKey = baseKey + "#metal";
                        if (textures.find(roughKey) == textures.end())
                            registerTexture(roughKey, extractChannelTexture(*srcTex, 1, roughKey));
                        if (textures.find(metalKey) == textures.end())
                            registerTexture(metalKey, extractChannelTexture(*srcTex, 2, metalKey));
                        mat.resolvedRoughnessKey = roughKey;
                        mat.resolvedMetallicKey = metalKey;
                    }
                }
            }
            else if (mat.specularGlossinessImageIndex >= 0 && static_cast<std::size_t>(mat.specularGlossinessImageIndex) < imageKeys.size())
            {
                const std::string& baseKey = imageKeys[static_cast<std::size_t>(mat.specularGlossinessImageIndex)];
                if (!baseKey.empty())
                {
                    const auto srcTex = outData.images[static_cast<std::size_t>(mat.specularGlossinessImageIndex)].decoded;
                    if (srcTex && srcTex->isValid())
                    {
                        // Specular-Glossiness stores glossiness in Alpha; roughness = 1 - glossiness.
                        const std::string roughKey = baseKey + "#rough_from_gloss";
                        if (textures.find(roughKey) == textures.end())
                            registerTexture(roughKey, extractChannelTexture(*srcTex, 3, roughKey, true));
                        mat.resolvedRoughnessKey = roughKey;
                    }
                }
            }
            if (mat.emissiveImageIndex >= 0 && static_cast<std::size_t>(mat.emissiveImageIndex) < imageKeys.size())
            {
                mat.resolvedEmissiveKey = imageKeys[static_cast<std::size_t>(mat.emissiveImageIndex)];
            }
            if (mat.occlusionImageIndex >= 0 && static_cast<std::size_t>(mat.occlusionImageIndex) < imageKeys.size())
            {
                mat.resolvedOcclusionKey = imageKeys[static_cast<std::size_t>(mat.occlusionImageIndex)];
            }
        }

        for (const auto& w : outData.warnings)
        {
            Logger::instance().warn("[glTF] " + w);
        }

        if (registeredTexCount > 0)
        {
            Logger::instance().info(
                "glTF/GLB '" + canonicalKey + "': " + std::to_string(outData.nodes.size()) +
                " mesh(es), " + std::to_string(registeredTexCount) + " texture(s) extracted."
            );
        }

        if (!projectRoot.empty() && PathResolver::isInsideDirectory(projectRoot, resolved))
        {
            if (AssetRecord* rec = registry.registerOrUpdate(projectRoot, resolved))
            {
                keyByGuid[rec->guid] = key;
                registry.setDependencies(rec->guid, outData.dependencies);
            }
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::shared_ptr<Mesh> AssetManager::loadModel(
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        // Support deterministic node-scoped glTF/GLB keys: "<path.glb>#node:<idx>"
        std::string basePath = filepath;
        std::string nodeSuffix;
        const std::size_t hashPos = filepath.find("#node:");
        if (hashPos != std::string::npos)
        {
            basePath = filepath.substr(0, hashPos);
            nodeSuffix = filepath.substr(hashPos);
        }

        std::string ext = std::filesystem::path(basePath).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (ext == ".gltf" || ext == ".glb")
        {
            std::filesystem::path resolved(basePath);
            std::string canonicalKey;
            if (!projectRoot.empty())
            {
                std::string migratedRel;
                if (PathResolver::resolveInProject(projectRoot, basePath, resolved, &migratedRel, nullptr))
                    canonicalKey = migratedRel;
                else
                    canonicalKey = PathResolver::normalizeSlashes(basePath);
            }
            else
            {
                canonicalKey = PathResolver::normalizeSlashes(basePath);
            }

            const std::string lookupKey = "obj:" + canonicalKey + nodeSuffix;
            const auto it = meshes.find(lookupKey);
            if (it != meshes.end() && it->second)
            {
                if (errorMessage) errorMessage->clear();
                return it->second;
            }

            GltfImportData data;
            if (!loadGltfScene(basePath, data, errorMessage))
            {
                return nullptr;
            }
            if (!nodeSuffix.empty())
            {
                const auto subIt = meshes.find(lookupKey);
                if (subIt != meshes.end() && subIt->second) return subIt->second;
                if (errorMessage) *errorMessage = "glTF sub-mesh not found: " + filepath;
                return nullptr;
            }
            return data.combinedMesh;
        }
        return loadObjMesh(filepath, errorMessage);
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
        tex->sourcePath = resolved.string();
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
                if (loadModel(rec.relativePath, &err))
                {
                    keyByGuid[rec.guid] = "obj:" + rec.relativePath;
                }
            }
            else if (rec.type == AssetType::Material)
            {
                std::string err;
                if (auto mat = loadMaterialAsset(rec.relativePath, &err))
                {
                    keyByGuid[rec.guid] = "mat:" + rec.relativePath;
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
            std::string ext = std::filesystem::path(rec->relativePath).extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            std::shared_ptr<Mesh> mesh;
            if (ext == ".gltf" || ext == ".glb")
            {
                GltfImportData data;
                if (!GltfLoader::loadScene(resolved.string(), data, errorMessage, rec->relativePath))
                    return false;
                mesh = data.combinedMesh;
                registry.setDependencies(rec->guid, data.dependencies);
            }
            else
            {
                mesh = ObjLoader::loadFromFile(resolved.string(), errorMessage);
            }
            if (!mesh) return false;
            const std::string key = "obj:" + rec->relativePath;
            meshes[key] = mesh;
            keyByGuid[rec->guid] = key;
            Logger::instance().info("Reimported model: " + rec->relativePath);
            return true;
        }
        if (rec->type == AssetType::Material)
        {
            auto mat = std::make_shared<MaterialAsset>();
            if (!mat->loadFromFile(resolved, projectRoot, errorMessage))
                return false;
            materials[rec->relativePath] = mat;
            keyByGuid[rec->guid] = "mat:" + rec->relativePath;
            Logger::instance().info("Reimported material: " + rec->relativePath);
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

    bool AssetManager::renameOrMoveAsset(
        const std::string& oldRelPath,
        const std::string& newRelPath,
        std::string* errorMessage
    )
    {
        if (projectRoot.empty())
        {
            if (errorMessage) *errorMessage = "No project root configured.";
            return false;
        }
        std::filesystem::path oldAbs, newAbs;
        std::string oldNorm, newNorm;
        if (!PathResolver::resolveInProject(projectRoot, oldRelPath, oldAbs, &oldNorm, errorMessage))
            return false;
        if (!PathResolver::resolveInProject(projectRoot, newRelPath, newAbs, &newNorm, errorMessage))
            return false;
        if (oldNorm == newNorm) return true;

        std::error_code ec;
        if (!std::filesystem::exists(oldAbs, ec))
        {
            if (errorMessage) *errorMessage = "Source asset does not exist: " + oldNorm;
            return false;
        }
        if (std::filesystem::exists(newAbs, ec))
        {
            if (errorMessage) *errorMessage = "Destination already exists: " + newNorm;
            return false;
        }
        if (newAbs.has_parent_path())
        {
            std::filesystem::create_directories(newAbs.parent_path(), ec);
        }
        std::filesystem::rename(oldAbs, newAbs, ec);
        if (ec)
        {
            if (errorMessage) *errorMessage = "Failed to rename/move asset: " + ec.message();
            return false;
        }

        const AssetRecord* rec = registry.findByRelativePath(oldNorm);
        const std::string guid = rec ? rec->guid : "";
        if (!guid.empty())
        {
            registry.moveOrRenameAsset(oldNorm, newNorm, projectRoot);
        }
        else
        {
            registry.registerOrUpdate(projectRoot, newAbs);
        }

        // Migrate cached entries so existing lookups stay coherent.
        const auto oldMeshIt = meshes.find("obj:" + oldNorm);
        if (oldMeshIt != meshes.end())
        {
            meshes["obj:" + newNorm] = std::move(oldMeshIt->second);
            meshes.erase(oldMeshIt);
            if (!guid.empty()) keyByGuid[guid] = "obj:" + newNorm;
        }
        const auto oldTexIt = textures.find(oldNorm);
        if (oldTexIt != textures.end())
        {
            auto tex = std::move(oldTexIt->second);
            tex->name = newNorm;
            textures[newNorm] = std::move(tex);
            textures.erase(oldTexIt);
            if (!guid.empty()) keyByGuid[guid] = newNorm;
            ++textureCacheVersion;
        }
        const auto oldMatIt = materials.find(oldNorm);
        if (oldMatIt != materials.end())
        {
            auto mat = std::move(oldMatIt->second);
            mat->relativePath = newNorm;
            materials[newNorm] = std::move(mat);
            materials.erase(oldMatIt);
            if (!guid.empty()) keyByGuid[guid] = "mat:" + newNorm;
        }

        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool AssetManager::deleteAsset(const std::string& relPath, std::string* errorMessage)
    {
        if (projectRoot.empty())
        {
            if (errorMessage) *errorMessage = "No project root configured.";
            return false;
        }
        std::filesystem::path absPath;
        std::string norm;
        if (!PathResolver::resolveInProject(projectRoot, relPath, absPath, &norm, errorMessage))
            return false;

        std::error_code ec;
        if (std::filesystem::exists(absPath, ec))
        {
            if (!std::filesystem::remove(absPath, ec) || ec)
            {
                if (errorMessage) *errorMessage = "Failed to delete asset: " + ec.message();
                return false;
            }
        }
        if (const AssetRecord* rec = registry.findByRelativePath(norm))
        {
            const std::string g = rec->guid;
            keyByGuid.erase(g);
            registry.removeByGuid(g);
        }
        meshes.erase("obj:" + norm);
        materials.erase(norm);
        if (textures.erase(norm) > 0) ++textureCacheVersion;
        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::shared_ptr<MaterialAsset> AssetManager::loadMaterialAsset(
        const std::string& relOrAbsPath,
        std::string* errorMessage
    )
    {
        if (relOrAbsPath.empty())
        {
            if (errorMessage) *errorMessage = "Material path is empty.";
            return nullptr;
        }

        std::filesystem::path resolved(relOrAbsPath);
        std::string canonicalKey;
        if (!projectRoot.empty())
        {
            std::string migrated;
            if (PathResolver::resolveInProject(projectRoot, relOrAbsPath, resolved, &migrated, nullptr))
            {
                canonicalKey = migrated;
            }
            else
            {
                canonicalKey = PathResolver::normalizeSlashes(relOrAbsPath);
            }
        }
        else
        {
            canonicalKey = PathResolver::normalizeSlashes(relOrAbsPath);
        }

        auto mat = std::make_shared<MaterialAsset>();
        std::string err;
        if (!mat->loadFromFile(resolved, projectRoot, &err))
        {
            diagnostics.push_back(AssetLoadDiagnostic{ "mat:" + canonicalKey, relOrAbsPath, err });
            if (errorMessage) *errorMessage = err;
            return nullptr;
        }
        mat->relativePath = canonicalKey;
        materials[canonicalKey] = mat;

        if (!projectRoot.empty() && PathResolver::isInsideDirectory(projectRoot, resolved))
        {
            if (AssetRecord* rec = registry.registerOrUpdate(projectRoot, resolved))
            {
                keyByGuid[rec->guid] = "mat:" + canonicalKey;
            }
        }

        if (errorMessage) errorMessage->clear();
        return mat;
    }

    std::shared_ptr<MaterialAsset> AssetManager::getMaterialAsset(const std::string& relPathOrId) const
    {
        if (relPathOrId.empty()) return nullptr;
        const std::string norm = PathResolver::normalizeSlashes(relPathOrId);
        auto it = materials.find(norm);
        if (it != materials.end()) return it->second;

        for (const auto& [_, mat] : materials)
        {
            if (mat && mat->id == relPathOrId) return mat;
        }
        return nullptr;
    }

    bool AssetManager::saveMaterialAsset(
        const std::string& relPath,
        const MaterialAsset& mat,
        std::string* errorMessage
    )
    {
        if (relPath.empty())
        {
            if (errorMessage) *errorMessage = "Material path is empty.";
            return false;
        }

        std::filesystem::path resolved(relPath);
        std::string canonicalKey = PathResolver::normalizeSlashes(relPath);
        if (!projectRoot.empty())
        {
            if (!PathResolver::resolveInProject(projectRoot, relPath, resolved, &canonicalKey, errorMessage))
                return false;
        }

        if (!mat.saveToFile(resolved, projectRoot, errorMessage))
            return false;

        auto copy = std::make_shared<MaterialAsset>(mat);
        copy->sanitize();
        copy->relativePath = canonicalKey;
        if (copy->id.empty())
        {
            copy->id = AssetRegistry::generateGuid("hmat:" + canonicalKey);
        }
        materials[canonicalKey] = copy;

        if (!projectRoot.empty() && PathResolver::isInsideDirectory(projectRoot, resolved))
        {
            if (AssetRecord* rec = registry.registerOrUpdate(projectRoot, resolved))
            {
                keyByGuid[rec->guid] = "mat:" + canonicalKey;
            }
        }

        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::shared_ptr<MaterialAsset> AssetManager::createMaterialAsset(
        const std::string& relPath,
        const MaterialAsset& initial,
        std::string* errorMessage
    )
    {
        MaterialAsset created = initial;
        if (created.id.empty())
        {
            created.id = AssetRegistry::generateGuid("hmat:" + relPath);
        }
        created.sanitize();
        if (!saveMaterialAsset(relPath, created, errorMessage))
            return nullptr;
        return getMaterialAsset(relPath);
    }

    std::shared_ptr<MaterialAsset> AssetManager::duplicateMaterialAsset(
        const std::string& sourceRelPath,
        const std::string& destRelPath,
        std::string* errorMessage
    )
    {
        auto src = getMaterialAsset(sourceRelPath);
        if (!src)
        {
            src = loadMaterialAsset(sourceRelPath, errorMessage);
            if (!src) return nullptr;
        }
        MaterialAsset copy = *src;
        copy.id = AssetRegistry::generateGuid("hmat:" + destRelPath);
        copy.name = std::filesystem::path(destRelPath).stem().string();
        copy.relativePath = PathResolver::normalizeSlashes(destRelPath);
        return createMaterialAsset(destRelPath, copy, errorMessage);
    }

    std::vector<std::string> AssetManager::listMaterialPaths() const
    {
        std::vector<std::string> out;
        out.reserve(materials.size());
        for (const auto& [k, _] : materials) out.push_back(k);
        std::sort(out.begin(), out.end());
        return out;
    }

    std::size_t AssetManager::getLoadedMaterialCount() const noexcept
    {
        return materials.size();
    }

    std::size_t AssetManager::applyMaterialToWorld(const std::string& relPath, World& world) const
    {
        auto mat = getMaterialAsset(relPath);
        if (!mat) return 0;
        const std::string norm = PathResolver::normalizeSlashes(relPath);
        std::size_t updated = 0;
        for (const auto& obj : world.getObjects())
        {
            if (!obj) continue;
            Material& m = obj->getMaterial();
            const std::string objNorm = PathResolver::normalizeSlashes(m.materialAssetPath);
            if ((!objNorm.empty() && objNorm == norm) ||
                (!mat->id.empty() && !m.materialId.empty() && m.materialId == mat->id))
            {
                mat->applyTo(m, norm);
                ++updated;
            }
        }
        return updated;
    }

    void AssetManager::clear()
    {
        meshes.clear();
        textures.clear();
        materials.clear();
        keyByGuid.clear();
        diagnostics.clear();
        registry.clear();
        ++textureCacheVersion;
        registerBuiltInTextures();
    }

    void AssetManager::swap(AssetManager& other) noexcept
    {
        std::swap(projectRoot, other.projectRoot);
        std::swap(registry, other.registry);
        meshes.swap(other.meshes);
        textures.swap(other.textures);
        materials.swap(other.materials);
        keyByGuid.swap(other.keyByGuid);
        diagnostics.swap(other.diagnostics);
        std::swap(textureCacheVersion, other.textureCacheVersion);
    }
}
