/**
 * @file MaterialAsset.hpp
 * @brief Reusable .hmat PBR material asset (HORIZON_MATERIAL 1) and texture slot definitions.
 */
#pragma once

#include "horizon/Scene/Material.hpp"

#include <filesystem>
#include <string>

namespace horizon
{
    inline constexpr int kMaterialAssetFormatVersion = 1;

    /// @brief Public enumeration TextureFilterMode declared in MaterialAsset.hpp.
    enum class TextureFilterMode
    {
        Linear,
        Nearest
    };

    /// @brief Public enumeration TextureWrapMode declared in MaterialAsset.hpp.
    enum class TextureWrapMode
    {
        Repeat,
        ClampToEdge
    };

    /// @brief Public struct MaterialAsset declared in MaterialAsset.hpp.
    struct MaterialAsset
    {
        int formatVersion = kMaterialAssetFormatVersion;
        std::string id;   // Stable GUID
        std::string name = "NewMaterial";

        Vec3 baseColor = Vec3(0.77f, 0.61f, 0.31f);
        float metallic = 0.08f;
        float roughness = 0.48f;
        float ao = 1.0f;
        float alpha = 1.0f;
        bool transparent = false;
        bool unlit = false;
        bool usePBR = true;

        bool emissionEnabled = false;
        Vec3 emissionColor = Vec3(0.0f, 0.0f, 0.0f);
        float emissionIntensity = 0.0f;

        std::string albedoMap;
        std::string normalMap;
        std::string metallicMap;
        std::string roughnessMap;

        float uvScaleX = 1.0f;
        float uvScaleY = 1.0f;
        float uvOffsetX = 0.0f;
        float uvOffsetY = 0.0f;
        TextureFilterMode filterMode = TextureFilterMode::Linear;
        TextureWrapMode wrapMode = TextureWrapMode::Repeat;

        // Runtime-only tracking (never written to .hmat).
        std::string relativePath;

        void resetToDefaults() noexcept;
        void sanitize() noexcept;

        void applyTo(Material& dst, const std::string& assetRelPath = {}) const;
        static MaterialAsset fromMaterial(
            const Material& src,
            const std::string& materialName,
            const std::string& existingId = {}
        );

        bool saveToFile(
            const std::filesystem::path& filepath,
            const std::filesystem::path& projectRoot = {},
            std::string* errorMessage = nullptr
        ) const;

        bool loadFromFile(
            const std::filesystem::path& filepath,
            const std::filesystem::path& projectRoot = {},
            std::string* errorMessage = nullptr
        );
    };
}
