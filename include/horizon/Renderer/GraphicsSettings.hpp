/**
 * @file GraphicsSettings.hpp
 * @brief Quality presets (Very Low to Custom) and renderer settings.
 */
#pragma once

#include "horizon/Renderer/EnvironmentSystems.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace horizon
{
    /// @brief Public enumeration QualityPreset declared in GraphicsSettings.hpp.
    enum class QualityPreset
    {
        VeryLow = 0,
        Low = 1,
        Medium = 2,
        High = 3,
        Custom = 4
    };

    inline const char* qualityPresetToString(QualityPreset p) noexcept
    {
        switch (p)
        {
        case QualityPreset::VeryLow: return "Very Low";
        case QualityPreset::Low: return "Low";
        case QualityPreset::Medium: return "Medium";
        case QualityPreset::High: return "High";
        case QualityPreset::Custom: return "Custom";
        }
        return "Medium";
    }

    /// @brief Public struct GraphicsSettings declared in GraphicsSettings.hpp.
    struct GraphicsSettings
    {
        QualityPreset preset = QualityPreset::Medium;

        bool enableLighting = true;
        bool enablePBR = true;
        bool enableShadows = true;
        bool enableSkybox = true;
        bool enableBloom = false;
        bool enableBackfaceCulling = true;
        bool wireframeMode = false;
        bool vsyncEnabled = true;
        bool showGrid = true;
        bool showAxes = true;
        bool showVehicleDebug = false;

        int shadowMapSize = 1024;
        int maxPointLights = 4;
        float renderScale = 1.0f; // Clamped [0.5, 1.0]; applied to offscreen viewport FBO.
        float exposure = 1.0f;
        float bloomStrength = 0.25f;

        float clearColor[3] = { 0.086f, 0.090f, 0.102f };
        float skyZenith[3] = { 0.10f, 0.14f, 0.21f };
        float skyHorizon[3] = { 0.34f, 0.31f, 0.28f };
        float skyGround[3] = { 0.09f, 0.09f, 0.10f };
        // Optional equirectangular skybox/environment texture key (.hdr, .png, .jpg) resolved via AssetManager.
        std::string skyboxTexture;
        float skyboxIntensity = 1.0f;

        // v0.38+: Rendering & Environment Foundations
        bool enableFrustumCulling = true;
        bool enableInstancing = true;
        bool enableLOD = true;
        float lodBias = 1.0f;
        float lodHysteresis = 4.0f;
        float vegetationDensity = 1.0f;        // 0..1 multiplier for vegetation instanced groups
        float vegetationRenderDistance = 420.0f;

        // Improved directional shadow parameters (single shadow map, texel-snapped PCF).
        // Note: Cascaded Shadow Maps (CSM) are NOT enabled in this release.
        float shadowDistance = 28.0f;          // Ortho half-extent (radius) in meters
        float shadowBiasScale = 1.0f;
        float shadowNormalBias = 0.02f;

        // Atmospheric fog & horizon sky integration.
        FogSettings fog{};
        bool enableAtmosphericBlend = true;
        float horizonHazeHeight = 0.16f;
        bool enableSunDisc = true;

        float nearPlane = 0.1f;
        float farPlane = 180.0f;

        void clampRenderScale() noexcept
        {
            if (!std::isfinite(renderScale)) renderScale = 1.0f;
            renderScale = std::clamp(renderScale, 0.5f, 1.0f);
        }

        void applyPreset(QualityPreset newPreset) noexcept
        {
            preset = newPreset;
            switch (newPreset)
            {
            case QualityPreset::VeryLow:
                enableLighting = false;
                enablePBR = false;
                enableShadows = false;
                enableSkybox = false;
                enableBloom = false;
                enableBackfaceCulling = true;
                enableFrustumCulling = true;
                enableInstancing = true;
                enableLOD = true;
                lodBias = 0.55f;
                vegetationDensity = 0.35f;
                vegetationRenderDistance = 180.0f;
                shadowMapSize = 0;
                shadowDistance = 16.0f;
                maxPointLights = 0;
                renderScale = 0.65f;
                showGrid = true;
                showAxes = true;
                break;

            case QualityPreset::Low:
                enableLighting = true;
                enablePBR = false;
                enableShadows = false;
                enableSkybox = false;
                enableBloom = false;
                enableBackfaceCulling = true;
                enableFrustumCulling = true;
                enableInstancing = true;
                enableLOD = true;
                lodBias = 0.75f;
                vegetationDensity = 0.60f;
                vegetationRenderDistance = 260.0f;
                shadowMapSize = 0;
                shadowDistance = 20.0f;
                maxPointLights = 2;
                renderScale = 0.85f;
                showGrid = true;
                showAxes = true;
                break;

            case QualityPreset::Medium:
                enableLighting = true;
                enablePBR = true;
                enableShadows = true;
                enableSkybox = true;
                enableBloom = false;
                enableBackfaceCulling = true;
                enableFrustumCulling = true;
                enableInstancing = true;
                enableLOD = true;
                lodBias = 1.0f;
                vegetationDensity = 0.85f;
                vegetationRenderDistance = 360.0f;
                shadowMapSize = 1024;
                shadowDistance = 24.0f;
                maxPointLights = 4;
                renderScale = 1.0f;
                showGrid = true;
                showAxes = true;
                break;

            case QualityPreset::High:
                enableLighting = true;
                enablePBR = true;
                enableShadows = true;
                enableSkybox = true;
                enableBloom = true;
                enableBackfaceCulling = true;
                enableFrustumCulling = true;
                enableInstancing = true;
                enableLOD = true;
                lodBias = 1.25f;
                vegetationDensity = 1.0f;
                vegetationRenderDistance = 480.0f;
                shadowMapSize = 2048;
                shadowDistance = 32.0f;
                maxPointLights = 8;
                renderScale = 1.0f;
                showGrid = true;
                showAxes = true;
                break;

            case QualityPreset::Custom:
                clampRenderScale();
                break;
            }
        }
    };
}
