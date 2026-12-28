#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    struct GltfEmbeddedImage
    {
        int imageIndex = -1;
        std::string name;
        std::string mimeType;
        std::string uri; // External relative URI if not embedded
        std::vector<std::uint8_t> rawBytes; // Raw encoded PNG/JPEG/etc bytes (from GLB bufferView or data: URI)
        std::shared_ptr<TextureData> decoded;
        std::string error; // Non-empty if decoding failed or MIME type is unsupported
    };

    struct GltfMaterialInfo
    {
        std::string name;
        Vec3 baseColor = Vec3(0.8f, 0.8f, 0.8f);
        float alpha = 1.0f;
        float metallic = 0.0f;
        float roughness = 0.65f;

        int baseColorImageIndex = -1;
        int baseColorTexCoord = 0;
        int normalImageIndex = -1;
        int normalTexCoord = 0;
        int metallicRoughnessImageIndex = -1;

        std::string baseColorTextureUri;
        std::string normalTextureUri;
        std::string metallicRoughnessTextureUri;

        // Populated by AssetManager::loadGltfScene() so Editor & SceneSerializer reuse exact texture keys.
        std::string resolvedAlbedoKey;
        std::string resolvedNormalKey;
        std::string resolvedMetallicKey;
        std::string resolvedRoughnessKey;
    };

    struct GltfNodeMesh
    {
        std::string name;
        std::shared_ptr<Mesh> mesh;
        GltfMaterialInfo material;
        Vec3 localPosition = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 localRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 localScale = Vec3(1.0f, 1.0f, 1.0f);
        int parentNodeIndex = -1;
    };

    struct GltfImportData
    {
        std::string sourcePath;
        std::shared_ptr<Mesh> combinedMesh; // Single baked mesh for simple preview/component use
        std::vector<GltfNodeMesh> nodes;    // Multi-mesh / hierarchy preserving import
        std::vector<GltfEmbeddedImage> images; // Extracted/decoded images indexed by glTF image index
        std::vector<std::string> dependencies; // External .bin / texture URIs relative to source
        std::vector<std::string> warnings;     // Non-fatal texture/MIME/decode diagnostics
        std::size_t totalVertices = 0;
        std::size_t totalTriangles = 0;
    };

    class GltfLoader
    {
    public:
        static bool loadScene(
            const std::string& filepath,
            GltfImportData& outData,
            std::string* errorMessage = nullptr,
            const std::string& assetPathOverride = {}
        );

        static std::shared_ptr<Mesh> loadCombinedMesh(
            const std::string& filepath,
            std::string* errorMessage = nullptr,
            const std::string& assetPathOverride = {}
        );
    };
}
