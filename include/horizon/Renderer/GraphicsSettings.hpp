#pragma once

#include <algorithm>
#include <cmath>

namespace horizon
{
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

        int shadowMapSize = 1024;
        int maxPointLights = 4;
        float renderScale = 1.0f; // Clamped [0.5, 1.0]; applied to offscreen viewport FBO.
        float exposure = 1.0f;
        float bloomStrength = 0.25f;

        float clearColor[3] = { 0.086f, 0.090f, 0.102f };
        float skyZenith[3] = { 0.10f, 0.14f, 0.21f };
        float skyHorizon[3] = { 0.34f, 0.31f, 0.28f };
        float skyGround[3] = { 0.09f, 0.09f, 0.10f };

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
                shadowMapSize = 0;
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
                shadowMapSize = 0;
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
                shadowMapSize = 1024;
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
                shadowMapSize = 2048;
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
