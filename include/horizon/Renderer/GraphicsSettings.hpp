#pragma once

namespace horizon
{
    enum class QualityPreset
    {
        Low,
        Medium,
        High
    };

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
        float exposure = 1.0f;
        float bloomStrength = 0.25f;

        float clearColor[3] = { 0.086f, 0.090f, 0.102f };
        float skyZenith[3] = { 0.10f, 0.14f, 0.21f };
        float skyHorizon[3] = { 0.34f, 0.31f, 0.28f };
        float skyGround[3] = { 0.09f, 0.09f, 0.10f };

        float nearPlane = 0.1f;
        float farPlane = 180.0f;

        void applyPreset(QualityPreset newPreset) noexcept
        {
            preset = newPreset;
            switch (newPreset)
            {
            case QualityPreset::Low:
                enableLighting = false;
                enablePBR = false;
                enableShadows = false;
                enableSkybox = false;
                enableBloom = false;
                enableBackfaceCulling = true;
                shadowMapSize = 0;
                maxPointLights = 0;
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
                showGrid = true;
                showAxes = true;
                break;
            }
        }
    };
}
