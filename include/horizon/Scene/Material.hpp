#pragma once

#include "horizon/Scene/Transform.hpp"

#include <string>

namespace horizon
{
    class Material
    {
    public:
        Material()
            : color(0.77f, 0.61f, 0.31f)
        {
        }

        explicit Material(const Vec3& materialColor)
            : color(materialColor)
        {
        }

        Vec3 color;

        // Legacy Blinn-Phong controls (kept for compatibility).
        float ambientStrength = 0.22f;
        float diffuseStrength = 0.85f;
        float specularStrength = 0.35f;
        float shininess = 32.0f;
        bool unlit = false;

        // PBR parameters (v0.27+).
        bool usePBR = true;
        float metallic = 0.08f;
        float roughness = 0.48f;
        float ao = 1.0f;

        Vec3 emissiveColor = Vec3(0.0f, 0.0f, 0.0f);
        float emissiveIntensity = 0.0f;
        bool emissionEnabled = false;

        float alpha = 1.0f;
        bool transparent = false;

        // Optional texture map names (resolved via AssetManager / built-ins).
        std::string albedoMap;
        std::string normalMap;
        std::string metallicMap;
        std::string roughnessMap;

        // Reusable .hmat asset reference (v0.35+). Empty = inline/local material.
        std::string materialAssetPath;
        std::string materialId;
        float uvScaleX = 1.0f;
        float uvScaleY = 1.0f;
        float uvOffsetX = 0.0f;
        float uvOffsetY = 0.0f;
    };
}
