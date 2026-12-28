#include "horizon/Scene/MaterialAsset.hpp"

#include "horizon/Assets/AssetRegistry.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        float clampFinite(float v, float lo, float hi, float fallback) noexcept
        {
            if (!std::isfinite(v)) return fallback;
            return std::clamp(v, lo, hi);
        }

        std::string toPortableTexRef(
            const std::string& raw,
            const std::filesystem::path& projectRoot
        )
        {
            if (raw.empty()) return {};
            // Leave built-in texture names ("white", "checker", etc.) and embedded keys intact.
            if (raw.rfind("embedded:", 0) == 0) return raw;
            if (!projectRoot.empty())
            {
                std::filesystem::path resolved;
                std::string migrated;
                if (PathResolver::resolveInProject(projectRoot, raw, resolved, &migrated, nullptr))
                {
                    return migrated;
                }
            }
            return PathResolver::normalizeSlashes(raw);
        }

        const char* filterToStr(TextureFilterMode m) noexcept
        {
            return (m == TextureFilterMode::Nearest) ? "nearest" : "linear";
        }

        TextureFilterMode strToFilter(const std::string& s) noexcept
        {
            return (s == "nearest") ? TextureFilterMode::Nearest : TextureFilterMode::Linear;
        }

        const char* wrapToStr(TextureWrapMode m) noexcept
        {
            return (m == TextureWrapMode::ClampToEdge) ? "clamp" : "repeat";
        }

        TextureWrapMode strToWrap(const std::string& s) noexcept
        {
            return (s == "clamp") ? TextureWrapMode::ClampToEdge : TextureWrapMode::Repeat;
        }
    }

    void MaterialAsset::resetToDefaults() noexcept
    {
        const std::string keepId = id;
        const std::string keepName = name;
        const std::string keepPath = relativePath;
        *this = MaterialAsset{};
        id = keepId;
        name = keepName;
        relativePath = keepPath;
    }

    void MaterialAsset::sanitize() noexcept
    {
        formatVersion = kMaterialAssetFormatVersion;
        baseColor.x = clampFinite(baseColor.x, 0.0f, 1.0f, 0.77f);
        baseColor.y = clampFinite(baseColor.y, 0.0f, 1.0f, 0.61f);
        baseColor.z = clampFinite(baseColor.z, 0.0f, 1.0f, 0.31f);
        metallic = clampFinite(metallic, 0.0f, 1.0f, 0.08f);
        roughness = clampFinite(roughness, 0.05f, 1.0f, 0.48f);
        ao = clampFinite(ao, 0.0f, 1.0f, 1.0f);
        alpha = clampFinite(alpha, 0.0f, 1.0f, 1.0f);
        emissionColor.x = clampFinite(emissionColor.x, 0.0f, 1.0f, 0.0f);
        emissionColor.y = clampFinite(emissionColor.y, 0.0f, 1.0f, 0.0f);
        emissionColor.z = clampFinite(emissionColor.z, 0.0f, 1.0f, 0.0f);
        emissionIntensity = clampFinite(emissionIntensity, 0.0f, 20.0f, 0.0f);
        uvScaleX = clampFinite(uvScaleX, 0.01f, 100.0f, 1.0f);
        uvScaleY = clampFinite(uvScaleY, 0.01f, 100.0f, 1.0f);
        uvOffsetX = clampFinite(uvOffsetX, -100.0f, 100.0f, 0.0f);
        uvOffsetY = clampFinite(uvOffsetY, -100.0f, 100.0f, 0.0f);
        if (name.empty()) name = "Material";
    }

    void MaterialAsset::applyTo(Material& dst, const std::string& assetRelPath) const
    {
        dst.color = baseColor;
        dst.metallic = metallic;
        dst.roughness = roughness;
        dst.ao = ao;
        dst.alpha = alpha;
        dst.transparent = transparent || (alpha < 0.99f);
        dst.unlit = unlit;
        dst.usePBR = usePBR;
        dst.emissionEnabled = emissionEnabled;
        dst.emissiveColor = emissionColor;
        dst.emissiveIntensity = emissionEnabled ? emissionIntensity : 0.0f;
        dst.albedoMap = albedoMap;
        dst.normalMap = normalMap;
        dst.metallicMap = metallicMap;
        dst.roughnessMap = roughnessMap;
        dst.uvScaleX = uvScaleX;
        dst.uvScaleY = uvScaleY;
        dst.uvOffsetX = uvOffsetX;
        dst.uvOffsetY = uvOffsetY;
        dst.materialId = id;
        dst.materialAssetPath = assetRelPath.empty() ? relativePath : PathResolver::normalizeSlashes(assetRelPath);
    }

    MaterialAsset MaterialAsset::fromMaterial(
        const Material& src,
        const std::string& materialName,
        const std::string& existingId
    )
    {
        MaterialAsset m;
        m.id = existingId.empty() ? AssetRegistry::generateGuid("hmat:" + materialName) : existingId;
        m.name = materialName.empty() ? "Material" : materialName;
        m.baseColor = src.color;
        m.metallic = src.metallic;
        m.roughness = src.roughness;
        m.ao = src.ao;
        m.alpha = src.alpha;
        m.transparent = src.transparent;
        m.unlit = src.unlit;
        m.usePBR = src.usePBR;
        m.emissionEnabled = src.emissionEnabled || (src.emissiveIntensity > 0.0001f);
        m.emissionColor = src.emissiveColor;
        m.emissionIntensity = src.emissiveIntensity;
        m.albedoMap = src.albedoMap;
        m.normalMap = src.normalMap;
        m.metallicMap = src.metallicMap;
        m.roughnessMap = src.roughnessMap;
        m.uvScaleX = src.uvScaleX;
        m.uvScaleY = src.uvScaleY;
        m.uvOffsetX = src.uvOffsetX;
        m.uvOffsetY = src.uvOffsetY;
        m.sanitize();
        return m;
    }

    bool MaterialAsset::saveToFile(
        const std::filesystem::path& filepath,
        const std::filesystem::path& projectRoot,
        std::string* errorMessage
    ) const
    {
        if (filepath.empty())
        {
            if (errorMessage) *errorMessage = "Material filepath is empty.";
            return false;
        }

        MaterialAsset clean = *this;
        if (clean.id.empty())
        {
            clean.id = AssetRegistry::generateGuid(filepath.string());
        }
        clean.sanitize();

        std::error_code ec;
        if (filepath.has_parent_path())
        {
            std::filesystem::create_directories(filepath.parent_path(), ec);
        }

        const std::filesystem::path tmp = filepath.string() + ".tmp";
        {
            std::ofstream f(tmp, std::ios::out | std::ios::trunc);
            if (!f.is_open())
            {
                if (errorMessage) *errorMessage = "Could not open material temp file for writing: " + tmp.string();
                return false;
            }

            f << "HORIZON_MATERIAL " << kMaterialAssetFormatVersion << "\n";
            f << "ID " << std::quoted(clean.id) << "\n";
            f << "NAME " << std::quoted(clean.name) << "\n";
            f << "BASE_COLOR " << clean.baseColor.x << " " << clean.baseColor.y << " " << clean.baseColor.z << "\n";
            f << "METALLIC " << clean.metallic << "\n";
            f << "ROUGHNESS " << clean.roughness << "\n";
            f << "AO " << clean.ao << "\n";
            f << "ALPHA " << clean.alpha << "\n";
            f << "TRANSPARENT " << (clean.transparent ? 1 : 0) << "\n";
            f << "UNLIT " << (clean.unlit ? 1 : 0) << "\n";
            f << "USE_PBR " << (clean.usePBR ? 1 : 0) << "\n";
            f << "EMISSION_ENABLED " << (clean.emissionEnabled ? 1 : 0) << "\n";
            f << "EMISSION " << clean.emissionColor.x << " " << clean.emissionColor.y << " " << clean.emissionColor.z
              << " " << clean.emissionIntensity << "\n";
            f << "ALBEDO_MAP " << std::quoted(toPortableTexRef(clean.albedoMap, projectRoot)) << "\n";
            f << "NORMAL_MAP " << std::quoted(toPortableTexRef(clean.normalMap, projectRoot)) << "\n";
            f << "METALLIC_MAP " << std::quoted(toPortableTexRef(clean.metallicMap, projectRoot)) << "\n";
            f << "ROUGHNESS_MAP " << std::quoted(toPortableTexRef(clean.roughnessMap, projectRoot)) << "\n";
            f << "UV_SCALE " << clean.uvScaleX << " " << clean.uvScaleY << "\n";
            f << "UV_OFFSET " << clean.uvOffsetX << " " << clean.uvOffsetY << "\n";
            f << "FILTER " << filterToStr(clean.filterMode) << "\n";
            f << "WRAP " << wrapToStr(clean.wrapMode) << "\n";
            f << "END_MATERIAL\n";
            f.flush();
            if (!f.good())
            {
                if (errorMessage) *errorMessage = "Failed writing material file: " + filepath.string();
                return false;
            }
        }

        std::filesystem::rename(tmp, filepath, ec);
        if (ec)
        {
            std::filesystem::remove(filepath, ec);
            ec.clear();
            std::filesystem::rename(tmp, filepath, ec);
            if (ec)
            {
                std::filesystem::remove(tmp, ec);
                if (errorMessage) *errorMessage = "Failed finalizing material file: " + ec.message();
                return false;
            }
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool MaterialAsset::loadFromFile(
        const std::filesystem::path& filepath,
        const std::filesystem::path& projectRoot,
        std::string* errorMessage
    )
    {
        std::ifstream f(filepath);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Material file not found: " + filepath.string();
            return false;
        }

        std::string header;
        int version = 0;
        if (!(f >> header >> version) || header != "HORIZON_MATERIAL")
        {
            if (errorMessage) *errorMessage = "Invalid material file header (expected HORIZON_MATERIAL).";
            return false;
        }
        if (version != kMaterialAssetFormatVersion)
        {
            if (errorMessage)
            {
                *errorMessage = "Unsupported HORIZON_MATERIAL version " + std::to_string(version) +
                    " (supported: " + std::to_string(kMaterialAssetFormatVersion) + ").";
            }
            return false;
        }

        MaterialAsset loaded;
        loaded.formatVersion = version;
        std::string key;
        bool sawEnd = false;

        while (f >> key)
        {
            if (key == "END_MATERIAL")
            {
                sawEnd = true;
                break;
            }
            else if (key == "ID")
            {
                if (!(f >> std::quoted(loaded.id))) { if (errorMessage) *errorMessage = "Malformed ID field."; return false; }
            }
            else if (key == "NAME")
            {
                if (!(f >> std::quoted(loaded.name))) { if (errorMessage) *errorMessage = "Malformed NAME field."; return false; }
            }
            else if (key == "BASE_COLOR")
            {
                if (!(f >> loaded.baseColor.x >> loaded.baseColor.y >> loaded.baseColor.z))
                {
                    if (errorMessage) *errorMessage = "Malformed BASE_COLOR field.";
                    return false;
                }
            }
            else if (key == "METALLIC") { if (!(f >> loaded.metallic)) return false; }
            else if (key == "ROUGHNESS") { if (!(f >> loaded.roughness)) return false; }
            else if (key == "AO") { if (!(f >> loaded.ao)) return false; }
            else if (key == "ALPHA") { if (!(f >> loaded.alpha)) return false; }
            else if (key == "TRANSPARENT") { int v = 0; if (!(f >> v)) return false; loaded.transparent = (v != 0); }
            else if (key == "UNLIT") { int v = 0; if (!(f >> v)) return false; loaded.unlit = (v != 0); }
            else if (key == "USE_PBR") { int v = 1; if (!(f >> v)) return false; loaded.usePBR = (v != 0); }
            else if (key == "EMISSION_ENABLED") { int v = 0; if (!(f >> v)) return false; loaded.emissionEnabled = (v != 0); }
            else if (key == "EMISSION")
            {
                if (!(f >> loaded.emissionColor.x >> loaded.emissionColor.y >> loaded.emissionColor.z >> loaded.emissionIntensity))
                {
                    if (errorMessage) *errorMessage = "Malformed EMISSION field.";
                    return false;
                }
            }
            else if (key == "ALBEDO_MAP")
            {
                if (!(f >> std::quoted(loaded.albedoMap))) { if (errorMessage) *errorMessage = "Malformed ALBEDO_MAP field."; return false; }
            }
            else if (key == "NORMAL_MAP")
            {
                if (!(f >> std::quoted(loaded.normalMap))) { if (errorMessage) *errorMessage = "Malformed NORMAL_MAP field."; return false; }
            }
            else if (key == "METALLIC_MAP")
            {
                if (!(f >> std::quoted(loaded.metallicMap))) { if (errorMessage) *errorMessage = "Malformed METALLIC_MAP field."; return false; }
            }
            else if (key == "ROUGHNESS_MAP")
            {
                if (!(f >> std::quoted(loaded.roughnessMap))) { if (errorMessage) *errorMessage = "Malformed ROUGHNESS_MAP field."; return false; }
            }
            else if (key == "UV_SCALE")
            {
                if (!(f >> loaded.uvScaleX >> loaded.uvScaleY)) return false;
            }
            else if (key == "UV_OFFSET")
            {
                if (!(f >> loaded.uvOffsetX >> loaded.uvOffsetY)) return false;
            }
            else if (key == "FILTER")
            {
                std::string s;
                if (!(f >> s)) return false;
                loaded.filterMode = strToFilter(s);
            }
            else if (key == "WRAP")
            {
                std::string s;
                if (!(f >> s)) return false;
                loaded.wrapMode = strToWrap(s);
            }
            else
            {
                // Forward-compatible: skip unknown line cleanly.
                std::string rest;
                std::getline(f, rest);
            }
        }

        if (!sawEnd)
        {
            if (errorMessage) *errorMessage = "Truncated material file (missing END_MATERIAL marker).";
            return false;
        }

        if (loaded.id.empty())
        {
            loaded.id = AssetRegistry::generateGuid(filepath.string());
        }
        loaded.sanitize();
        if (!projectRoot.empty())
        {
            loaded.relativePath = PathResolver::makeRelativeNormalized(projectRoot, filepath);
        }
        else
        {
            loaded.relativePath = PathResolver::normalizeSlashes(filepath);
        }

        *this = std::move(loaded);
        if (errorMessage) errorMessage->clear();
        return true;
    }
}
