#include "horizon/UI/VehicleHUD.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Vehicle/VehicleAssetConfig.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace horizon
{
    namespace
    {
        constexpr float kPi = 3.14159265358979323846f;

        float clampFinite(float v, float lo, float hi, float fallback) noexcept
        {
            if (!std::isfinite(v)) return fallback;
            return std::clamp(v, lo, hi);
        }

        // Smooth analytical alpha blend onto an RGBA8 canvas (zero external libs).
        void blendPixel(std::vector<std::uint8_t>& px, int w, int h, int x, int y,
                        float r, float g, float b, float a) noexcept
        {
            if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.001f) return;
            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)) * 4u;
            const float ca = std::clamp(a, 0.0f, 1.0f);
            const float inv = 1.0f - ca;
            px[idx + 0] = static_cast<std::uint8_t>(std::clamp(px[idx + 0] * inv + r * ca + 0.5f, 0.0f, 255.0f));
            px[idx + 1] = static_cast<std::uint8_t>(std::clamp(px[idx + 1] * inv + g * ca + 0.5f, 0.0f, 255.0f));
            px[idx + 2] = static_cast<std::uint8_t>(std::clamp(px[idx + 2] * inv + b * ca + 0.5f, 0.0f, 255.0f));
            px[idx + 3] = 255;
        }

        float distToSegment(float px, float py, float ax, float ay, float bx, float by) noexcept
        {
            const float dx = bx - ax;
            const float dy = by - ay;
            const float l2 = dx * dx + dy * dy;
            if (l2 < 1e-6f) return std::hypot(px - ax, py - ay);
            const float t = std::clamp(((px - ax) * dx + (py - ay) * dy) / l2, 0.0f, 1.0f);
            return std::hypot(px - (ax + t * dx), py - (ay + t * dy));
        }

        void drawCapsuleAA(std::vector<std::uint8_t>& px, int w, int h,
                           float x0, float y0, float x1, float y1, float halfW,
                           float r, float g, float b, float alpha = 1.0f) noexcept
        {
            const int minX = std::max(0, static_cast<int>(std::floor(std::min(x0, x1) - halfW - 2.0f)));
            const int maxX = std::min(w - 1, static_cast<int>(std::ceil(std::max(x0, x1) + halfW + 2.0f)));
            const int minY = std::max(0, static_cast<int>(std::floor(std::min(y0, y1) - halfW - 2.0f)));
            const int maxY = std::min(h - 1, static_cast<int>(std::ceil(std::max(y0, y1) + halfW + 2.0f)));
            for (int y = minY; y <= maxY; ++y)
            {
                for (int x = minX; x <= maxX; ++x)
                {
                    const float d = distToSegment(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, x0, y0, x1, y1);
                    const float cov = std::clamp(halfW + 0.85f - d, 0.0f, 1.0f);
                    if (cov > 0.001f) blendPixel(px, w, h, x, y, r, g, b, cov * alpha);
                }
            }
        }

        // Clean automotive geometric vector-stroke font for classic dial numerals & tiny legends.
        struct Seg { float x0, y0, x1, y1; };
        void getGlyphSegs(char ch, const Seg*& out, int& count) noexcept
        {
            static constexpr Seg k0[] = { {0.2f,0.0f,0.8f,0.0f},{0.8f,0.0f,1.0f,0.2f},{1.0f,0.2f,1.0f,0.8f},{1.0f,0.8f,0.8f,1.0f},{0.8f,1.0f,0.2f,1.0f},{0.2f,1.0f,0.0f,0.8f},{0.0f,0.8f,0.0f,0.2f},{0.0f,0.2f,0.2f,0.0f} };
            static constexpr Seg k1[] = { {0.25f,0.20f,0.58f,0.0f},{0.58f,0.0f,0.58f,1.0f},{0.20f,1.0f,0.92f,1.0f} };
            static constexpr Seg k2[] = { {0.05f,0.22f,0.25f,0.0f},{0.25f,0.0f,0.78f,0.0f},{0.78f,0.0f,0.98f,0.18f},{0.98f,0.18f,0.98f,0.38f},{0.98f,0.38f,0.04f,1.0f},{0.04f,1.0f,0.98f,1.0f} };
            static constexpr Seg k3[] = { {0.08f,0.14f,0.25f,0.0f},{0.25f,0.0f,0.80f,0.0f},{0.80f,0.0f,0.98f,0.18f},{0.98f,0.18f,0.98f,0.36f},{0.98f,0.36f,0.74f,0.49f},{0.34f,0.49f,0.74f,0.49f},{0.74f,0.49f,1.0f,0.65f},{1.0f,0.65f,1.0f,0.84f},{1.0f,0.84f,0.80f,1.0f},{0.80f,1.0f,0.22f,1.0f},{0.22f,1.0f,0.04f,0.84f} };
            static constexpr Seg k4[] = { {0.74f,1.0f,0.74f,0.0f},{0.74f,0.0f,0.04f,0.68f},{0.04f,0.68f,1.0f,0.68f} };
            static constexpr Seg k5[] = { {0.94f,0.0f,0.12f,0.0f},{0.12f,0.0f,0.06f,0.46f},{0.06f,0.46f,0.78f,0.46f},{0.78f,0.46f,0.98f,0.62f},{0.98f,0.62f,0.98f,0.84f},{0.98f,0.84f,0.78f,1.0f},{0.78f,1.0f,0.20f,1.0f},{0.20f,1.0f,0.04f,0.84f} };
            static constexpr Seg k6[] = { {0.86f,0.06f,0.68f,0.0f},{0.68f,0.0f,0.24f,0.0f},{0.24f,0.0f,0.04f,0.24f},{0.04f,0.24f,0.04f,0.82f},{0.04f,0.82f,0.24f,1.0f},{0.24f,1.0f,0.78f,1.0f},{0.78f,1.0f,0.98f,0.82f},{0.98f,0.82f,0.98f,0.62f},{0.98f,0.62f,0.78f,0.46f},{0.78f,0.46f,0.06f,0.46f} };
            static constexpr Seg k7[] = { {0.04f,0.0f,0.98f,0.0f},{0.98f,0.0f,0.38f,1.0f} };
            static constexpr Seg k8[] = { {0.22f,0.0f,0.78f,0.0f},{0.78f,0.0f,0.96f,0.16f},{0.96f,0.16f,0.96f,0.36f},{0.96f,0.36f,0.76f,0.49f},{0.76f,0.49f,0.24f,0.49f},{0.24f,0.49f,0.04f,0.36f},{0.04f,0.36f,0.04f,0.16f},{0.04f,0.16f,0.22f,0.0f},{0.24f,0.49f,0.02f,0.66f},{0.02f,0.66f,0.02f,0.84f},{0.02f,0.84f,0.22f,1.0f},{0.22f,1.0f,0.78f,1.0f},{0.78f,1.0f,0.98f,0.84f},{0.98f,0.84f,0.98f,0.66f},{0.98f,0.66f,0.76f,0.49f} };
            static constexpr Seg k9[] = { {0.14f,0.94f,0.32f,1.0f},{0.32f,1.0f,0.76f,1.0f},{0.76f,1.0f,0.96f,0.76f},{0.96f,0.76f,0.96f,0.18f},{0.96f,0.18f,0.76f,0.0f},{0.76f,0.0f,0.22f,0.0f},{0.22f,0.0f,0.04f,0.18f},{0.04f,0.18f,0.04f,0.38f},{0.04f,0.38f,0.22f,0.54f},{0.22f,0.54f,0.94f,0.54f} };
            static constexpr Seg kK[] = { {0.1f,0.0f,0.1f,1.0f},{0.92f,0.0f,0.1f,0.54f},{0.34f,0.38f,0.95f,1.0f} };
            static constexpr Seg kM[] = { {0.05f,1.0f,0.05f,0.0f},{0.05f,0.0f,0.50f,0.62f},{0.50f,0.62f,0.95f,0.0f},{0.95f,0.0f,0.95f,1.0f} };
            static constexpr Seg kH[] = { {0.1f,0.0f,0.1f,1.0f},{0.9f,0.0f,0.9f,1.0f},{0.1f,0.5f,0.9f,0.5f} };
            static constexpr Seg kR[] = { {0.1f,1.0f,0.1f,0.0f},{0.1f,0.0f,0.78f,0.0f},{0.78f,0.0f,0.96f,0.16f},{0.96f,0.16f,0.96f,0.36f},{0.96f,0.36f,0.78f,0.52f},{0.78f,0.52f,0.1f,0.52f},{0.52f,0.52f,0.96f,1.0f} };
            static constexpr Seg kP[] = { {0.1f,1.0f,0.1f,0.0f},{0.1f,0.0f,0.78f,0.0f},{0.78f,0.0f,0.96f,0.16f},{0.96f,0.16f,0.96f,0.38f},{0.96f,0.38f,0.78f,0.54f},{0.78f,0.54f,0.1f,0.54f} };
            static constexpr Seg kX[] = { {0.12f,0.22f,0.88f,0.98f},{0.88f,0.22f,0.12f,0.98f} };
            static constexpr Seg kSlash[] = { {0.86f,0.0f,0.14f,1.0f} };
            #define RET_G(arr) do { out = (arr); count = static_cast<int>(sizeof(arr)/sizeof((arr)[0])); return; } while (0)
            switch (ch)
            {
                case '0': RET_G(k0); case '1': RET_G(k1); case '2': RET_G(k2); case '3': RET_G(k3); case '4': RET_G(k4);
                case '5': RET_G(k5); case '6': RET_G(k6); case '7': RET_G(k7); case '8': RET_G(k8); case '9': RET_G(k9);
                case 'K': case 'k': RET_G(kK); case 'M': case 'm': RET_G(kM); case 'H': case 'h': RET_G(kH);
                case 'R': case 'r': RET_G(kR); case 'P': case 'p': RET_G(kP); case 'X': case 'x': RET_G(kX);
                case '/': RET_G(kSlash);
                default: out = nullptr; count = 0; return;
            }
            #undef RET_G
        }

        void drawTextCentered(std::vector<std::uint8_t>& px, int w, int h,
                              float cx, float cy, const char* text, float charH, float strokeW,
                              float r, float g, float b, float alpha = 1.0f) noexcept
        {
            if (!text || !*text) return;
            const int len = static_cast<int>(std::strlen(text));
            const float charW = charH * 0.62f;
            const float gap = charH * 0.20f;
            const float totalW = len * charW + (len - 1) * gap;
            float x = cx - totalW * 0.5f;
            const float y = cy - charH * 0.5f;
            for (int i = 0; i < len; ++i)
            {
                const Seg* segs = nullptr;
                int cnt = 0;
                getGlyphSegs(text[i], segs, cnt);
                for (int s = 0; s < cnt; ++s)
                {
                    drawCapsuleAA(px, w, h,
                                  x + segs[s].x0 * charW, y + segs[s].y0 * charH,
                                  x + segs[s].x1 * charW, y + segs[s].y1 * charH,
                                  strokeW, r, g, b, alpha);
                }
                x += charW + gap;
            }
        }

        void drawClassicDialFace(
            std::vector<std::uint8_t>& px,
            int sz,
            float maxValue,
            float majorStep,
            float minorStep,
            float labelScaleDiv,
            float redlineStartValue,
            bool isTacho,
            const VehicleHUDConfig& cfg
        )
        {
            px.assign(static_cast<std::size_t>(sz) * static_cast<std::size_t>(sz) * 4u, 0u);
            const float c = sz * 0.5f;
            const float R = sz * 0.49f;
            const float aStart = cfg.sweepStartDeg * kPi / 180.0f;
            const float aSpan = (cfg.sweepEndDeg - cfg.sweepStartDeg) * kPi / 180.0f;

            // 1. Matte black dial base + layered metallic outer bezel + subtle warm-white inner perimeter glow.
            for (int y = 0; y < sz; ++y)
            {
                for (int x = 0; x < sz; ++x)
                {
                    const float dx = (static_cast<float>(x) + 0.5f - c) / R;
                    const float dy = (static_cast<float>(y) + 0.5f - c) / R;
                    const float rr = std::hypot(dx, dy);

                    // Top-left studio highlight for realistic metallic bezel depth
                    const float lightBias = 0.5f - 0.5f * (dx * 0.65f + dy * 0.76f);
                    float cr = 12.0f, cg = 13.0f, cb = 16.0f;
                    if (rr >= 0.94f)
                    {
                        const float sheen = 72.0f + 98.0f * lightBias;
                        cr = sheen; cg = sheen * 1.01f; cb = sheen * 1.04f;
                    }
                    else if (rr >= 0.91f)
                    {
                        // Inner chamfer groove
                        const float groove = 26.0f + 22.0f * (1.0f - lightBias);
                        cr = groove; cg = groove; cb = groove + 3.0f;
                    }
                    else
                    {
                        // Deep matte black face with subtle warm-white backlit perimeter halo
                        const float innerGlow = std::pow(std::clamp((rr - 0.40f) / 0.51f, 0.0f, 1.0f), 2.4f) * 24.0f;
                        const float topSheen = std::clamp(0.18f - (dx * 0.35f + dy * 0.65f) * 0.25f, 0.0f, 0.20f) * 32.0f;
                        cr = 10.0f + innerGlow * 1.04f + topSheen;
                        cg = 11.0f + innerGlow * 0.98f + topSheen;
                        cb = 14.0f + innerGlow * 0.90f + topSheen * 1.08f;
                    }

                    // Vivid crimson redline arc band on tachometer
                    if (isTacho && redlineStartValue < maxValue && rr >= 0.775f && rr <= 0.855f)
                    {
                        float ang = std::atan2(dx, -dy); // CW from straight UP
                        const float norm = (ang - aStart) / aSpan;
                        const float redNorm = redlineStartValue / maxValue;
                        if (norm >= redNorm && norm <= 1.003f)
                        {
                            const float edge = std::min({ (rr - 0.775f) / 0.008f, (0.855f - rr) / 0.008f, 1.0f });
                            const float blend = std::clamp(edge, 0.0f, 1.0f) * 0.88f;
                            cr = cr * (1.0f - blend) + 222.0f * blend;
                            cg = cg * (1.0f - blend) + 34.0f * blend;
                            cb = cb * (1.0f - blend) + 30.0f * blend;
                        }
                    }

                    // Subtle inner decorative ring (classic sports car)
                    if (std::fabs(rr - 0.54f) < 0.0045f)
                    {
                        cr = cr * 0.65f + 128.0f * 0.35f;
                        cg = cg * 0.65f + 126.0f * 0.35f;
                        cb = cb * 0.65f + 120.0f * 0.35f;
                    }

                    const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(sz) + static_cast<std::size_t>(x)) * 4u;
                    px[idx + 0] = static_cast<std::uint8_t>(std::clamp(cr, 0.0f, 255.0f));
                    px[idx + 1] = static_cast<std::uint8_t>(std::clamp(cg, 0.0f, 255.0f));
                    px[idx + 2] = static_cast<std::uint8_t>(std::clamp(cb, 0.0f, 255.0f));
                    px[idx + 3] = 255;
                }
            }

            // 2. Crisp white & crimson ticks + bold automotive numerals.
            const float rOuter = R * 0.875f;
            const int totalMinors = std::max(1, static_cast<int>(std::round(maxValue / std::max(1.0f, minorStep))));
            const float stepVal = maxValue / static_cast<float>(totalMinors);
            for (int i = 0; i <= totalMinors; ++i)
            {
                const float val = i * stepVal;
                const float norm = std::clamp(val / maxValue, 0.0f, 1.0f);
                const float ang = aStart + norm * aSpan;
                const float sx = std::sin(ang);
                const float sy = -std::cos(ang);
                const bool isMajor = (std::fabs(std::fmod(val + 0.01f, majorStep)) < 0.25f);
                const bool isRed = isTacho && (val + 0.5f >= redlineStartValue);
                const float tr = isRed ? 240.0f : 246.0f;
                const float tg = isRed ? 48.0f : 244.0f;
                const float tb = isRed ? 40.0f : 238.0f;
                const float len = isMajor ? R * 0.125f : R * 0.068f;
                const float hw = isMajor ? (sz * 0.0085f) : (sz * 0.0040f);
                drawCapsuleAA(px, sz, sz,
                              c + sx * (rOuter - len), c + sy * (rOuter - len),
                              c + sx * rOuter, c + sy * rOuter,
                              hw, tr, tg, tb, isMajor ? 1.0f : 0.88f);

                if (isMajor)
                {
                    const int dispNum = static_cast<int>(std::round(val / labelScaleDiv));
                    char buf[16]{};
                    std::snprintf(buf, sizeof(buf), "%d", dispNum);
                    const float rLabel = R * (isTacho ? 0.585f : 0.575f);
                    drawTextCentered(px, sz, sz,
                                     c + sx * rLabel, c + sy * rLabel,
                                     buf,
                                     sz * (isTacho ? 0.088f : 0.056f),
                                     sz * (isTacho ? 0.0088f : 0.0062f),
                                     isRed ? 245.0f : 248.0f, isRed ? 62.0f : 246.0f, isRed ? 52.0f : 240.0f, 1.0f);
                }
            }

            // 3. Restrained legend label at bottom center.
            if (isTacho)
            {
                drawTextCentered(px, sz, sz, c, c + R * 0.34f, "X1000", sz * 0.036f, sz * 0.0038f, 198.0f, 196.0f, 188.0f, 0.90f);
                drawTextCentered(px, sz, sz, c, c + R * 0.45f, "RPM", sz * 0.044f, sz * 0.0044f, 224.0f, 222.0f, 214.0f, 0.92f);
            }
            else
            {
                drawTextCentered(px, sz, sz, c, c + R * 0.36f, "KM/H", sz * 0.050f, sz * 0.0048f, 224.0f, 222.0f, 214.0f, 0.92f);
            }

            // 4. Center needle boss ring (frames V0.5 3D needle hub).
            for (int y = static_cast<int>(c - R * 0.14f); y <= static_cast<int>(c + R * 0.14f); ++y)
            {
                for (int x = static_cast<int>(c - R * 0.14f); x <= static_cast<int>(c + R * 0.14f); ++x)
                {
                    const float rr = std::hypot(static_cast<float>(x) + 0.5f - c, static_cast<float>(y) + 0.5f - c) / R;
                    if (rr < 0.092f)
                        blendPixel(px, sz, sz, x, y, 22.0f, 23.0f, 27.0f, 1.0f);
                    else if (rr < 0.104f)
                        blendPixel(px, sz, sz, x, y, 130.0f, 134.0f, 140.0f, 0.85f);
                }
            }

            // 5. Optional horizontal UV flip for V0.5 Dial_* meshes (u=1 is left / -X, u=0 is right / +X).
            if (cfg.flipInteriorDialU)
            {
                for (int y = 0; y < sz; ++y)
                {
                    std::uint8_t* row = px.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(sz) * 4u;
                    for (int x = 0; x < sz / 2; ++x)
                    {
                        const int xr = sz - 1 - x;
                        for (int k = 0; k < 4; ++k)
                            std::swap(row[x * 4 + k], row[xr * 4 + k]);
                    }
                }
            }
        }
    }

    void VehicleHUDConfig::sanitize() noexcept
    {
        maxSpeedKmh = clampFinite(maxSpeedKmh, 60.0f, 480.0f, 240.0f);
        speedMajorStepKmh = clampFinite(speedMajorStepKmh, 10.0f, 80.0f, 20.0f);
        speedMinorStepKmh = clampFinite(speedMinorStepKmh, 5.0f, speedMajorStepKmh, 10.0f);

        maxRpm = clampFinite(maxRpm, 3000.0f, 16000.0f, 8000.0f);
        idleRpm = clampFinite(idleRpm, 400.0f, maxRpm * 0.5f, 900.0f);
        redlineRpm = clampFinite(redlineRpm, idleRpm + 500.0f, maxRpm, 7200.0f);

        sweepStartDeg = clampFinite(sweepStartDeg, -170.0f, -45.0f, -135.0f);
        sweepEndDeg = clampFinite(sweepEndDeg, 45.0f, 170.0f, 135.0f);
        if (sweepEndDeg <= sweepStartDeg + 60.0f)
        {
            sweepStartDeg = -135.0f;
            sweepEndDeg = 135.0f;
        }

        speedNeedleResponseHz = clampFinite(speedNeedleResponseHz, 1.0f, 60.0f, 12.0f);
        rpmNeedleResponseHz = clampFinite(rpmNeedleResponseHz, 1.0f, 60.0f, 16.0f);
        interiorDialTextureSize = std::clamp(interiorDialTextureSize, 128, 1024);
        interiorDialEmissiveIntensity = clampFinite(interiorDialEmissiveIntensity, 0.0f, 2.0f, 0.62f);
        interiorNeedleEmissiveIntensity = clampFinite(interiorNeedleEmissiveIntensity, 0.0f, 2.5f, 0.72f);
    }

    VehicleHUD::VehicleHUD()
    {
        config.sanitize();
        reset();
    }

    void VehicleHUD::configure(const VehicleHUDConfig& cfg) noexcept
    {
        config = cfg;
        config.sanitize();
    }

    void VehicleHUD::configureFromVehicle(const VehicleConfig& physCfg) noexcept
    {
        config.idleRpm = physCfg.drivetrain.idleRpm;
        config.redlineRpm = physCfg.drivetrain.redlineRpm;
        // Round tachometer scale up cleanly to the nearest 1000 RPM above redline.
        const float ceilK = std::ceil((physCfg.drivetrain.redlineRpm + 400.0f) / 1000.0f) * 1000.0f;
        config.maxRpm = std::max(6000.0f, ceilK);
        config.sanitize();
    }

    void VehicleHUD::reset() noexcept
    {
        data = VehicleInstrumentData{};
        std::snprintf(data.gearLabel, sizeof(data.gearLabel), "N");
        gauge = VehicleGaugeState{};
        gauge.speedNeedleAngleDeg = config.sweepStartDeg;
        gauge.speedWorldRotZDeg = config.needleZeroRotZDeg;
        gauge.rpmNeedleAngleDeg = config.sweepStartDeg;
        gauge.rpmWorldRotZDeg = config.needleZeroRotZDeg;
    }

    float VehicleHUD::normalizedToScreenAngleDeg(float norm01) const noexcept
    {
        const float n = clampFinite(norm01, 0.0f, 1.0f, 0.0f);
        return config.sweepStartDeg + (config.sweepEndDeg - config.sweepStartDeg) * n;
    }

    float VehicleHUD::normalizedToWorldRotZDeg(float norm01) const noexcept
    {
        // Rotating -span around local +Z sweeps the needle clockwise from the 0 tick to full scale.
        // V0.5 needles are baked pointing straight UP (+Y) -> zero sits at +135 deg.
        // V0.6 needles are baked pointing directly at the 0 tick (-135 deg) -> zero sits at 0 deg.
        const float n = clampFinite(norm01, 0.0f, 1.0f, 0.0f);
        const float spanDeg = config.sweepEndDeg - config.sweepStartDeg;
        return config.needleZeroRotZDeg - spanDeg * n;
    }

    void VehicleHUD::collectTelemetry(
        const VehicleTelemetry& telemetry,
        bool engineRunning,
        const VehicleHUDLightingInputs& lights
    ) noexcept
    {
        data.engineRunning = engineRunning;
        data.lights = lights;
        data.hasParkGear = false;
        data.hasFaultTelemetry = false;

        // Authoritative speed from physics (handle negative velocity in reverse & reject NaN/Inf).
        const float signedKmh = std::isfinite(telemetry.forwardSpeedMs) ? (telemetry.forwardSpeedMs * 3.6f) : 0.0f;
        const float magKmh = std::isfinite(telemetry.speedKmh) ? std::max(0.0f, telemetry.speedKmh) : std::fabs(signedKmh);
        data.signedSpeedKmh = signedKmh;
        data.speedKmhMagnitude = std::max(0.0f, magKmh);

        // Authoritative engine RPM from Jolt/Horizon drivetrain (0 when engine is shut down).
        const float rawRpm = (engineRunning && std::isfinite(telemetry.engineRpm)) ? telemetry.engineRpm : 0.0f;
        data.engineRpm = std::clamp(rawRpm, 0.0f, config.maxRpm);
        data.inRedline = engineRunning && (rawRpm >= config.redlineRpm);

        // Authoritative transmission gear (-1=R, 0=N, 1..N=Fwd).
        data.currentGear = telemetry.currentGear;
        if (telemetry.currentGear < 0)
            std::snprintf(data.gearLabel, sizeof(data.gearLabel), "R");
        else if (telemetry.currentGear == 0)
            std::snprintf(data.gearLabel, sizeof(data.gearLabel), "N");
        else
            std::snprintf(data.gearLabel, sizeof(data.gearLabel), "%d", std::clamp(telemetry.currentGear, 1, 9));

        data.throttle = clampFinite(telemetry.throttle, 0.0f, 1.0f, 0.0f);
        data.brake = clampFinite(telemetry.brake, 0.0f, 1.0f, 0.0f);
        data.handbrakeActive = telemetry.handbrake;
        data.brakeActive = (data.brake > 0.08f) || telemetry.handbrake;
        data.isReversing = (data.currentGear < 0) || (data.signedSpeedKmh < -0.5f);

        bool anyAbs = false;
        for (const auto& ws : telemetry.wheels)
        {
            if (ws.absActive) { anyAbs = true; break; }
        }
        data.absActive = anyAbs;
    }

    void VehicleHUD::updateNeedles(float dt) noexcept
    {
        const float safeDt = (std::isfinite(dt) && dt > 0.0f) ? std::min(dt, 0.25f) : 0.0f;

        if (!gauge.initialized)
        {
            gauge.speedDisplayKmh = std::clamp(data.speedKmhMagnitude, 0.0f, config.maxSpeedKmh);
            gauge.rpmDisplay = std::clamp(data.engineRpm, 0.0f, config.maxRpm);
            gauge.initialized = true;
        }
        else if (safeDt > 0.0f)
        {
            const float aSpeed = 1.0f - std::exp(-config.speedNeedleResponseHz * safeDt);
            const float aRpm = 1.0f - std::exp(-config.rpmNeedleResponseHz * safeDt);
            gauge.speedDisplayKmh += (data.speedKmhMagnitude - gauge.speedDisplayKmh) * aSpeed;
            gauge.rpmDisplay += (data.engineRpm - gauge.rpmDisplay) * aRpm;
        }

        // Strict finite clamp to configured dial ranges.
        gauge.speedDisplayKmh = clampFinite(gauge.speedDisplayKmh, 0.0f, config.maxSpeedKmh, 0.0f);
        gauge.rpmDisplay = clampFinite(gauge.rpmDisplay, 0.0f, config.maxRpm, 0.0f);

        gauge.speedNormalized = gauge.speedDisplayKmh / config.maxSpeedKmh;
        gauge.rpmNormalized = gauge.rpmDisplay / config.maxRpm;

        gauge.speedNeedleAngleDeg = normalizedToScreenAngleDeg(gauge.speedNormalized);
        gauge.speedWorldRotZDeg = normalizedToWorldRotZDeg(gauge.speedNormalized);
        gauge.rpmNeedleAngleDeg = normalizedToScreenAngleDeg(gauge.rpmNormalized);
        gauge.rpmWorldRotZDeg = normalizedToWorldRotZDeg(gauge.rpmNormalized);
    }

    void VehicleHUD::update(
        const VehicleTelemetry& telemetry,
        bool engineRunning,
        const VehicleHUDLightingInputs& lights,
        float dt
    ) noexcept
    {
        collectTelemetry(telemetry, engineRunning, lights);
        updateNeedles(dt);
    }

    void VehicleHUD::snapNeedlesToTarget() noexcept
    {
        gauge.speedDisplayKmh = std::clamp(data.speedKmhMagnitude, 0.0f, config.maxSpeedKmh);
        gauge.rpmDisplay = std::clamp(data.engineRpm, 0.0f, config.maxRpm);
        gauge.initialized = true;
        updateNeedles(0.0f);
    }

    std::shared_ptr<TextureData> VehicleHUD::generateSpeedometerTexture() const
    {
        auto tex = std::make_shared<TextureData>();
        tex->name = kSpeedoDialTexKey;
        tex->width = config.interiorDialTextureSize;
        tex->height = config.interiorDialTextureSize;
        tex->channels = 4;
        drawClassicDialFace(tex->pixels, tex->width, config.maxSpeedKmh, config.speedMajorStepKmh,
                            config.speedMinorStepKmh, 1.0f, config.maxSpeedKmh + 100.0f, false, config);
        return tex;
    }

    std::shared_ptr<TextureData> VehicleHUD::generateTachometerTexture() const
    {
        auto tex = std::make_shared<TextureData>();
        tex->name = kTachoDialTexKey;
        tex->width = config.interiorDialTextureSize;
        tex->height = config.interiorDialTextureSize;
        tex->channels = 4;
        drawClassicDialFace(tex->pixels, tex->width, config.maxRpm, 1000.0f,
                            250.0f, 1000.0f, config.redlineRpm, true, config);
        return tex;
    }

    InteriorDashboardStatus VehicleHUD::installInteriorDashboard(
        AssetManager& assets,
        World& world,
        const VehicleVisualInstance& visualInst
    )
    {
        dashStatus = InteriorDashboardStatus{};
        if (!visualInst.valid) return dashStatus;

        if (!config.preserveNativeDials)
        {
            // Generate & register procedural classic dial textures ONCE (zero per-frame uploads).
            assets.registerTexture(kSpeedoDialTexKey, generateSpeedometerTexture());
            assets.registerTexture(kTachoDialTexKey, generateTachometerTexture());
        }

        auto applyDialMat = [&](std::uint64_t id, const char* texKey) -> bool {
            GameObject* obj = world.findObjectById(id);
            if (!obj) return false;
            auto& m = obj->getMaterial();
            m.usePBR = true;
            m.color = Vec3(1.0f, 1.0f, 1.0f);
            m.metallic = 0.08f;
            m.roughness = 0.42f;
            m.doubleSided = true;
            if (!config.preserveNativeDials)
                m.albedoMap = texKey;
            if (config.enableInteriorEmissive)
            {
                m.emissionEnabled = true;
                m.emissiveMap = config.preserveNativeDials ? m.albedoMap : texKey;
                m.emissiveColor = Vec3(1.0f, 0.96f, 0.88f);
                m.emissiveIntensity = config.interiorDialEmissiveIntensity;
            }
            return true;
        };

        auto styleNeedle = [&](std::uint64_t id) -> bool {
            GameObject* obj = world.findObjectById(id);
            if (!obj) return false;
            auto applyOrange = [&](GameObject& g) {
                auto& m = g.getMaterial();
                m.usePBR = true;
                m.color = Vec3(0.95f, 0.17f, 0.05f);
                m.metallic = 0.08f;
                m.roughness = 0.35f;
                m.doubleSided = true;
                if (config.enableInteriorEmissive)
                {
                    m.emissionEnabled = true;
                    m.emissiveMap.clear();
                    m.emissiveColor = Vec3(0.98f, 0.18f, 0.06f);
                    m.emissiveIntensity = config.interiorNeedleEmissiveIntensity;
                }
            };
            if (obj->getMesh() != nullptr)
            {
                applyOrange(*obj);
            }
            else
            {
                // Multi-primitive needle (e.g., V0.6 Needle_Orange + Plastic_Black cap): illuminate only the blade.
                for (const auto* child : world.getChildren(id))
                {
                    if (!child || child->getMesh() == nullptr) continue;
                    GameObject* cg = world.findObjectById(child->getId());
                    if (!cg) continue;
                    const auto& c = cg->getMaterial().color;
                    if (c.x > 0.3f && c.x > c.z * 2.0f)
                        applyOrange(*cg);
                }
            }
            return true;
        };

        dashStatus.speedoDialBound = applyDialMat(visualInst.dialSpeedometerId, kSpeedoDialTexKey);
        dashStatus.tachoDialBound = applyDialMat(visualInst.dialTachometerId, kTachoDialTexKey);
        dashStatus.speedoNeedleBound = styleNeedle(visualInst.needleSpeedometerId);
        dashStatus.tachoNeedleBound = styleNeedle(visualInst.needleTachometerId);

        // Fuel & Coolant Temp telemetry do not exist in Jolt/Horizon; keep needles parked honestly at neutral rest.
        dashStatus.fuelNeedleParked = (world.findObjectById(visualInst.needleFuelId) != nullptr);
        dashStatus.tempNeedleParked = (world.findObjectById(visualInst.needleTemperatureId) != nullptr);

        return dashStatus;
    }

    void VehicleHUD::syncInteriorNeedles(World& world, const VehicleVisualInstance& visualInst) const noexcept
    {
        if (!visualInst.valid) return;
        if (GameObject* sp = world.findObjectById(visualInst.needleSpeedometerId))
        {
            Vec3 r = visualInst.needleSpeedometerRestRot;
            r.z = gauge.speedWorldRotZDeg;
            sp->getTransform().rotation = r;
        }
        if (GameObject* tc = world.findObjectById(visualInst.needleTachometerId))
        {
            Vec3 r = visualInst.needleTachometerRestRot;
            r.z = gauge.rpmWorldRotZDeg;
            tc->getTransform().rotation = r;
        }
    }
}
