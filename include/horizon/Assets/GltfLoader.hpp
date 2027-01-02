/**
 * @file GltfLoader.hpp
 * @brief glTF 2.0 and GLB binary model loader backed by vendored cgltf.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Material.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public struct GltfEmbeddedImage declared in GltfLoader.hpp.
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

    /// @brief Public struct GltfMaterialInfo declared in GltfLoader.hpp.
    struct GltfMaterialInfo
    {
        std::string name;
        // Stored in sRGB to match Horizon Material/Inspector/SceneSerializer convention.
        Vec3 baseColor = Vec3(0.8f, 0.8f, 0.8f);
        float alpha = 1.0f;
        float metallic = 0.0f;
        float roughness = 0.65f;

        Vec3 emissiveColor = Vec3(0.0f, 0.0f, 0.0f);
        float emissiveIntensity = 0.0f;
        bool emissionEnabled = false;

        AlphaMode alphaMode = AlphaMode::Opaque;
        float alphaCutoff = 0.5f;
        bool doubleSided = false;
        float occlusionStrength = 1.0f;
        bool convertedFromSpecGloss = false;

        int baseColorImageIndex = -1;
        int baseColorTexCoord = 0;
        int normalImageIndex = -1;
        int normalTexCoord = 0;
        int metallicRoughnessImageIndex = -1;
        int specularGlossinessImageIndex = -1;
        int emissiveImageIndex = -1;
        int occlusionImageIndex = -1;

        std::string baseColorTextureUri;
        std::string normalTextureUri;
        std::string metallicRoughnessTextureUri;
        std::string emissiveTextureUri;
        std::string occlusionTextureUri;

        // Populated by AssetManager::loadGltfScene() so Editor & SceneSerializer reuse exact texture keys.
        std::string resolvedAlbedoKey;
        std::string resolvedNormalKey;
        std::string resolvedMetallicKey;
        std::string resolvedRoughnessKey;
        std::string resolvedEmissiveKey;
        std::string resolvedOcclusionKey;
    };

    /// @brief Public struct GltfNodeMesh declared in GltfLoader.hpp.
    struct GltfNodeMesh
    {
        std::string name;
        std::shared_ptr<Mesh> mesh; // nullptr for preserved empty transform parent nodes
        GltfMaterialInfo material;
        Vec3 localPosition = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 localRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 localScale = Vec3(1.0f, 1.0f, 1.0f);
        int parentNodeIndex = -1;

        bool hasMesh() const noexcept { return mesh != nullptr; }
    };

    /// @brief Public struct GltfImportData declared in GltfLoader.hpp.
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

    /// @brief Public class GltfLoader declared in GltfLoader.hpp.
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
