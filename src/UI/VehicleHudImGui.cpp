#include "horizon/UI/VehicleHUD.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace horizon
{
    namespace
    {
        constexpr float kPi = 3.14159265358979323846f;

        ImU32 colRGBA(int r, int g, int b, int a = 255) noexcept
        {
            return IM_COL32(r, g, b, a);
        }

        void drawTextCentered(ImDrawList* dl, ImFont* font, float fontSize, const ImVec2& center, ImU32 col, const char* text)
        {
            if (!text || !*text) return;
            const ImVec2 sz = font->CalcTextSizeA(fontSize, 1000.0f, 0.0f, text);
            dl->AddText(font, fontSize, ImVec2(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f), col, text);
        }

        void drawArcThick(ImDrawList* dl, const ImVec2& center, float r, float a0, float a1,
                          ImU32 col, float thickness, int segs = 28)
        {
            dl->PathClear();
            dl->PathArcTo(center, r, a0, a1, segs);
            dl->PathStroke(col, ImDrawFlags_None, thickness);
        }

        // Draws one classic sports-car analog gauge (black dial, layered metallic bezel, white ticks, red needle, glass reflection).
        void drawAnalogGauge(
            ImDrawList* dl,
            ImFont* font,
            const ImVec2& center,
            float radius,
            float sweepStartDeg,
            float sweepEndDeg,
            float maxVal,
            float majorStep,
            float minorStep,
            float labelDiv,
            float redlineStartVal,
            bool isTacho,
            float needleAngleDeg,
            const char* unitLine1,
            const char* unitLine2,
            float digitalValue,
            const char* digitalFmt
        )
        {
            const float s = radius / 96.0f;

            // Subtle ambient drop shadow for clean separation from road asphalt & sky
            dl->AddCircleFilled(ImVec2(center.x, center.y + 4.0f * s), radius + 9.0f * s, colRGBA(0, 0, 0, 95), 64);
            dl->AddCircleFilled(ImVec2(center.x, center.y + 2.0f * s), radius + 5.0f * s, colRGBA(0, 0, 0, 120), 64);

            // Outer brushed-metallic bezel with top-left specular & bottom-right shadow
            dl->AddCircleFilled(center, radius + 7.5f * s, colRGBA(52, 55, 62, 255), 64);
            drawArcThick(dl, center, radius + 5.2f * s, -kPi * 0.90f, kPi * 0.12f, colRGBA(182, 186, 194, 240), 3.6f * s, 32);
            drawArcThick(dl, center, radius + 5.2f * s,  kPi * 0.12f, kPi * 1.10f, colRGBA(78, 82, 88, 240),   3.6f * s, 32);
            dl->AddCircle(center, radius + 7.5f * s, colRGBA(28, 30, 34, 255), 64, 1.4f * s);
            dl->AddCircle(center, radius + 1.8f * s, colRGBA(22, 23, 27, 255), 64, 3.0f * s);

            // Matte-black concave dial face + restrained warm-white inner perimeter backlight
            dl->AddCircleFilled(center, radius, colRGBA(11, 12, 15, 246), 64);
            dl->AddCircle(center, radius - 3.5f * s, colRGBA(235, 226, 206, 22), 64, 7.0f * s);
            dl->AddCircle(center, radius - 0.8f * s, colRGBA(210, 204, 192, 65), 64, 1.1f * s);
            dl->AddCircle(center, radius * 0.56f, colRGBA(198, 194, 186, 46), 48, 1.0f * s);

            // Sweep math: 0 deg = straight UP (-pi/2 in screen radians), CW positive
            const float aStartRad = (sweepStartDeg - 90.0f) * kPi / 180.0f;
            const float aSpanRad = (sweepEndDeg - sweepStartDeg) * kPi / 180.0f;

            // Crimson redline arc band on tachometer
            if (isTacho && redlineStartVal < maxVal)
            {
                const float redNorm = std::clamp(redlineStartVal / maxVal, 0.0f, 1.0f);
                const float ra0 = aStartRad + aSpanRad * redNorm;
                const float ra1 = aStartRad + aSpanRad;
                drawArcThick(dl, center, radius * 0.825f, ra0, ra1, colRGBA(215, 32, 26, 225), 6.2f * s, 20);
            }

            // Crisp major & minor tick marks + numerals
            const int totalTicks = std::max(1, static_cast<int>(std::round(maxVal / std::max(1.0f, minorStep))));
            const float stepVal = maxVal / static_cast<float>(totalTicks);
            const float rOuter = radius * 0.885f;
            for (int i = 0; i <= totalTicks; ++i)
            {
                const float val = i * stepVal;
                const float norm = std::clamp(val / maxVal, 0.0f, 1.0f);
                const float ang = aStartRad + aSpanRad * norm;
                const float ca = std::cos(ang);
                const float sa = std::sin(ang);
                const bool isMajor = (std::fabs(std::fmod(val + 0.01f, majorStep)) < 0.25f);
                const bool isSub = !isMajor && isTacho && (std::fabs(std::fmod(val + 0.01f, 500.0f)) < 0.5f);
                const bool isRed = isTacho && (val + 0.5f >= redlineStartVal);

                const float len = isMajor ? radius * 0.125f : (isSub ? radius * 0.082f : radius * 0.055f);
                const float thk = isMajor ? 2.6f * s : (isSub ? 1.6f * s : 1.1f * s);
                const ImU32 tcol = isRed
                    ? colRGBA(238, 46, 38, isMajor ? 255 : 225)
                    : colRGBA(246, 244, 238, isMajor ? 252 : 205);
                dl->AddLine(ImVec2(center.x + ca * (rOuter - len), center.y + sa * (rOuter - len)),
                            ImVec2(center.x + ca * rOuter, center.y + sa * rOuter),
                            tcol, thk);

                if (isMajor)
                {
                    char buf[16]{};
                    std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::round(val / labelDiv)));
                    const float rLab = radius * (isTacho ? 0.645f : 0.635f);
                    const float fSz = (isTacho ? 18.0f : 11.4f) * s;
                    const ImU32 ncol = isRed ? colRGBA(246, 66, 54, 255) : colRGBA(246, 244, 238, 255);
                    drawTextCentered(dl, font, fSz, ImVec2(center.x + ca * rLab, center.y + sa * rLab), ncol, buf);
                }
            }

            // Legend & subtle digital inset readout inside lower dial face
            if (unitLine1 && *unitLine1)
                drawTextCentered(dl, font, 9.8f * s, ImVec2(center.x, center.y + radius * 0.30f), colRGBA(186, 184, 176, 220), unitLine1);
            if (unitLine2 && *unitLine2)
                drawTextCentered(dl, font, 10.6f * s, ImVec2(center.x, center.y + radius * 0.43f), colRGBA(218, 214, 206, 235), unitLine2);

            if (digitalFmt && *digitalFmt)
            {
                char dbuf[24]{};
                std::snprintf(dbuf, sizeof(dbuf), digitalFmt, digitalValue);
                const ImVec2 boxMin(center.x - 28.0f * s, center.y + radius * 0.56f);
                const ImVec2 boxMax(center.x + 28.0f * s, center.y + radius * 0.77f);
                dl->AddRectFilled(boxMin, boxMax, colRGBA(6, 7, 9, 230), 3.0f * s);
                dl->AddRect(boxMin, boxMax, colRGBA(88, 92, 98, 170), 3.0f * s, 0, 1.0f * s);
                drawTextCentered(dl, font, 12.5f * s,
                                 ImVec2((boxMin.x + boxMax.x) * 0.5f, (boxMin.y + boxMax.y) * 0.5f),
                                 colRGBA(238, 232, 218, 245), dbuf);
            }

            // Mechanical tapered red needle with offset drop shadow & counterweight tail
            const float nRad = (needleAngleDeg - 90.0f) * kPi / 180.0f;
            const float nx = std::cos(nRad);
            const float ny = std::sin(nRad);
            const float px = -ny;
            const float py = nx;
            const float tipR = radius * 0.80f;
            const float tailR = radius * 0.20f;
            const float baseHalf = 3.2f * s;
            const float tipHalf = 0.85f * s;

            // Shadow
            const ImVec2 shOff(2.2f * s, 2.8f * s);
            dl->AddQuadFilled(
                ImVec2(center.x - nx * tailR + px * baseHalf + shOff.x, center.y - ny * tailR + py * baseHalf + shOff.y),
                ImVec2(center.x - nx * tailR - px * baseHalf + shOff.x, center.y - ny * tailR - py * baseHalf + shOff.y),
                ImVec2(center.x + nx * tipR - px * tipHalf + shOff.x, center.y + ny * tipR - py * tipHalf + shOff.y),
                ImVec2(center.x + nx * tipR + px * tipHalf + shOff.x, center.y + ny * tipR + py * tipHalf + shOff.y),
                colRGBA(0, 0, 0, 130)
            );
            // Counterweight tail
            dl->AddQuadFilled(
                ImVec2(center.x - nx * tailR + px * (baseHalf * 1.15f), center.y - ny * tailR + py * (baseHalf * 1.15f)),
                ImVec2(center.x - nx * tailR - px * (baseHalf * 1.15f), center.y - ny * tailR - py * (baseHalf * 1.15f)),
                ImVec2(center.x - px * baseHalf, center.y - py * baseHalf),
                ImVec2(center.x + px * baseHalf, center.y + py * baseHalf),
                colRGBA(36, 38, 42, 255)
            );
            // Tapered red blade + crisp highlight spine
            dl->AddQuadFilled(
                ImVec2(center.x + px * baseHalf, center.y + py * baseHalf),
                ImVec2(center.x - px * baseHalf, center.y - py * baseHalf),
                ImVec2(center.x + nx * tipR - px * tipHalf, center.y + ny * tipR - py * tipHalf),
                ImVec2(center.x + nx * tipR + px * tipHalf, center.y + ny * tipR + py * tipHalf),
                colRGBA(228, 36, 26, 255)
            );
            dl->AddLine(center, ImVec2(center.x + nx * (tipR * 0.94f), center.y + ny * (tipR * 0.94f)),
                        colRGBA(255, 118, 86, 175), 1.0f * s);

            // Center metallic cap
            dl->AddCircleFilled(center, 11.5f * s, colRGBA(34, 36, 42, 255), 32);
            dl->AddCircle(center, 11.5f * s, colRGBA(168, 172, 180, 210), 32, 1.5f * s);
            dl->AddCircleFilled(center, 5.2f * s, colRGBA(145, 148, 156, 235), 24);
            dl->AddCircleFilled(ImVec2(center.x - 1.2f * s, center.y - 1.2f * s), 2.4f * s, colRGBA(220, 224, 230, 180), 16);

            // Subtle glass reflection arc across upper-left quadrant (restrained!)
            drawArcThick(dl, center, radius * 0.895f, -kPi * 0.92f, -kPi * 0.42f, colRGBA(255, 255, 255, 16), 9.0f * s, 20);
        }

        void drawLampPill(ImDrawList* dl, ImFont* font, const ImVec2& minP, const ImVec2& maxP,
                          float fSz, const char* label, bool active, ImU32 activeBg, ImU32 activeFg, float rounding)
        {
            const ImU32 bg = active ? activeBg : colRGBA(20, 22, 26, 185);
            const ImU32 bd = active ? activeFg : colRGBA(64, 68, 76, 130);
            const ImU32 fg = active ? activeFg : colRGBA(84, 88, 96, 145);
            dl->AddRectFilled(minP, maxP, bg, rounding);
            dl->AddRect(minP, maxP, bd, rounding, 0, active ? 1.3f : 0.9f);
            drawTextCentered(dl, font, fSz, ImVec2((minP.x + maxP.x) * 0.5f, (minP.y + maxP.y) * 0.5f), fg, label);
        }
    }

    void VehicleHudRenderer::renderScreenSpace(
        const VehicleHUD& hud,
        VehicleCameraMode cameraMode,
        float viewportWidth,
        float viewportHeight,
        bool visible
    )
    {
        if (!visible || viewportWidth < 200.0f || viewportHeight < 150.0f) return;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImGuiIO& io = ImGui::GetIO();
        ImFont* font = (io.Fonts && io.Fonts->Fonts.Size > 1) ? io.Fonts->Fonts[1] : ImGui::GetFont();
        if (!dl || !font) return;

        const VehicleHUDConfig& cfg = hud.getConfig();
        const VehicleInstrumentData& d = hud.getData();
        const VehicleGaugeState& g = hud.getGaugeState();

        const float scale = std::clamp(std::min(viewportWidth / 1280.0f, viewportHeight / 720.0f), 0.68f, 1.85f);

        const bool leftBlink = (d.lights.leftIndicatorOn || d.lights.hazardsOn) && d.lights.blinkPhaseOn;
        const bool rightBlink = (d.lights.rightIndicatorOn || d.lights.hazardsOn) && d.lights.blinkPhaseOn;
        const bool hiBeam = d.lights.highBeamOn;
        const bool loBeam = d.lights.headlightsOn && !hiBeam;

        // INTERIOR CAMERA: Dashboard-mounted 3D dials are already rendered behind the steering wheel!
        // Show ONLY a compact minimal gear + active tell-tale strip in the top-right corner (NO duplicate speedo/tacho!).
        if (cameraMode == VehicleCameraMode::Interior)
        {
            const float pad = 16.0f * scale;
            const float h = 40.0f * scale;
            const float w = 290.0f * scale;
            const ImVec2 pMax(viewportWidth - pad, pad + h);
            const ImVec2 pMin(pMax.x - w, pad);

            dl->AddRectFilled(pMin, pMax, colRGBA(16, 17, 21, 210), 6.0f * scale);
            dl->AddRect(pMin, pMax, colRGBA(120, 118, 110, 150), 6.0f * scale, 0, 1.2f * scale);

            // Gear box
            const ImVec2 gMin(pMin.x + 6.0f * scale, pMin.y + 5.0f * scale);
            const ImVec2 gMax(gMin.x + 34.0f * scale, pMax.y - 5.0f * scale);
            dl->AddRectFilled(gMin, gMax, colRGBA(10, 11, 14, 240), 4.0f * scale);
            const ImU32 gCol = d.currentGear < 0 ? colRGBA(240, 130, 52, 255)
                             : (d.currentGear == 0 ? colRGBA(198, 196, 188, 240) : colRGBA(248, 246, 240, 255));
            drawTextCentered(dl, font, 20.0f * scale, ImVec2((gMin.x + gMax.x) * 0.5f, (gMin.y + gMax.y) * 0.5f), gCol, d.gearLabel);

            // Real active tell-tales only (ABS / BRK / HB / ENG OFF / lights)
            float x = gMax.x + 8.0f * scale;
            const float py0 = pMin.y + 8.0f * scale;
            const float py1 = pMax.y - 8.0f * scale;
            const float pw = 31.0f * scale;
            const float gap = 4.0f * scale;
            const float fs = 10.5f * scale;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw * 0.72f, py1), fs, "<", leftBlink, colRGBA(24, 92, 34, 230), colRGBA(84, 240, 108, 255), 3.0f * scale);
            x += pw * 0.72f + gap;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw, py1), fs, hiBeam ? "HI" : "HL", hiBeam || loBeam,
                         hiBeam ? colRGBA(24, 58, 132, 230) : colRGBA(24, 86, 44, 220),
                         hiBeam ? colRGBA(120, 188, 255, 255) : colRGBA(92, 236, 132, 255), 3.0f * scale);
            x += pw + gap;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw * 0.72f, py1), fs, ">", rightBlink, colRGBA(24, 92, 34, 230), colRGBA(84, 240, 108, 255), 3.0f * scale);
            x += pw * 0.72f + gap + 3.0f * scale;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw + 3.0f * scale, py1), fs, "ABS", d.absActive, colRGBA(120, 74, 14, 235), colRGBA(255, 198, 56, 255), 3.0f * scale);
            x += pw + 3.0f * scale + gap;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw + 2.0f * scale, py1), fs, "BRK", d.brakeActive, colRGBA(118, 22, 18, 235), colRGBA(255, 76, 62, 255), 3.0f * scale);
            x += pw + 2.0f * scale + gap;
            drawLampPill(dl, font, ImVec2(x, py0), ImVec2(x + pw, py1), fs, d.engineRunning ? "HB" : "OFF",
                         d.engineRunning ? d.handbrakeActive : true,
                         colRGBA(128, 22, 18, 235), colRGBA(255, 86, 66, 255), 3.0f * scale);
            return;
        }

        // CHASE & FREE CAMERAS: Classic sports-car screen-space cluster tucked cleanly along bottom edge
        // so the vehicle's rear bumper, tail-lights, and license plate stay completely clear above the pod.
        const float r = 74.0f * scale;
        const float podW = 148.0f * scale;
        const float gapX = 24.0f * scale;
        const float clusterHalfW = r + gapX + podW * 0.5f;
        const float marginBottom = 14.0f * scale;
        const float cxCenter = viewportWidth * 0.5f;
        const float cyDials = viewportHeight - marginBottom - r - 6.0f * scale;

        // Place speedometer lower-left & tachometer lower-right flanking the center car silhouette
        const float sideSpan = std::min(viewportWidth * 0.5f - r - 24.0f * scale, clusterHalfW + 46.0f * scale);
        const ImVec2 speedoC(cxCenter - sideSpan, cyDials);
        const ImVec2 tachoC(cxCenter + sideSpan, cyDials);

        // Center supporting instrument pod (Gear, Digital Speed/RPM, Real Tell-Tales, Lighting Indicators)
        const float podH = 104.0f * scale;
        const ImVec2 pMin(cxCenter - podW * 0.5f, cyDials + r - podH - 1.0f * scale);
        const ImVec2 pMax(cxCenter + podW * 0.5f, cyDials + r - 1.0f * scale);
        dl->AddRectFilled(ImVec2(pMin.x, pMin.y + 3.0f * scale), ImVec2(pMax.x, pMax.y + 3.0f * scale), colRGBA(0, 0, 0, 95), 9.0f * scale);
        dl->AddRectFilled(pMin, pMax, colRGBA(16, 17, 21, 226), 8.0f * scale);
        dl->AddRect(pMin, pMax, colRGBA(140, 138, 132, 165), 8.0f * scale, 0, 1.3f * scale);
        dl->AddLine(ImVec2(pMin.x + 12.0f * scale, pMin.y + 1.5f * scale),
                    ImVec2(pMax.x - 12.0f * scale, pMin.y + 1.5f * scale),
                    colRGBA(210, 206, 198, 110), 1.0f * scale);

        // Gear indicator display
        const ImVec2 gearMin(cxCenter - 25.0f * scale, pMin.y + 8.0f * scale);
        const ImVec2 gearMax(cxCenter + 25.0f * scale, pMin.y + 49.0f * scale);
        dl->AddRectFilled(gearMin, gearMax, colRGBA(9, 10, 13, 248), 5.0f * scale);
        dl->AddRect(gearMin, gearMax,
                    d.inRedline ? colRGBA(238, 52, 42, 230) : colRGBA(88, 92, 100, 185),
                    5.0f * scale, 0, 1.3f * scale);
        const ImU32 gearCol = d.currentGear < 0 ? colRGBA(244, 138, 52, 255)
                            : (d.currentGear == 0 ? colRGBA(198, 196, 188, 240)
                            : (d.inRedline ? colRGBA(255, 76, 58, 255) : colRGBA(248, 246, 240, 255)));
        drawTextCentered(dl, font, 28.0f * scale, ImVec2(cxCenter, (gearMin.y + gearMax.y) * 0.5f), gearCol, d.gearLabel);

        // Lighting tell-tales flanking Gear
        const float lSz = 10.5f * scale;
        drawLampPill(dl, font, ImVec2(pMin.x + 8.0f * scale, pMin.y + 10.0f * scale), ImVec2(gearMin.x - 7.0f * scale, pMin.y + 28.0f * scale),
                     lSz, "<", leftBlink, colRGBA(24, 92, 34, 235), colRGBA(84, 240, 108, 255), 3.0f * scale);
        drawLampPill(dl, font, ImVec2(gearMax.x + 7.0f * scale, pMin.y + 10.0f * scale), ImVec2(pMax.x - 8.0f * scale, pMin.y + 28.0f * scale),
                     lSz, ">", rightBlink, colRGBA(24, 92, 34, 235), colRGBA(84, 240, 108, 255), 3.0f * scale);
        drawLampPill(dl, font, ImVec2(pMin.x + 8.0f * scale, pMin.y + 32.0f * scale), ImVec2(gearMin.x - 7.0f * scale, pMin.y + 49.0f * scale),
                     9.0f * scale, hiBeam ? "HI" : "HL", hiBeam || loBeam,
                     hiBeam ? colRGBA(24, 58, 132, 235) : colRGBA(24, 86, 44, 225),
                     hiBeam ? colRGBA(120, 188, 255, 255) : colRGBA(92, 236, 132, 255), 3.0f * scale);
        drawLampPill(dl, font, ImVec2(gearMax.x + 7.0f * scale, pMin.y + 32.0f * scale), ImVec2(pMax.x - 8.0f * scale, pMin.y + 49.0f * scale),
                     9.0f * scale, d.engineRunning ? "ON" : "OFF", true,
                     d.engineRunning ? colRGBA(26, 66, 42, 210) : colRGBA(128, 24, 18, 235),
                     d.engineRunning ? colRGBA(124, 224, 152, 240) : colRGBA(255, 104, 82, 255), 3.0f * scale);

        // Compact authoritative digital speed + RPM readout row
        char dSpd[24]{};
        std::snprintf(dSpd, sizeof(dSpd), "%s%.0f", (d.isReversing && d.speedKmhMagnitude >= 0.5f) ? "-" : "", d.speedKmhMagnitude);
        char dRpm[24]{};
        std::snprintf(dRpm, sizeof(dRpm), "%.0f", d.engineRpm);
        drawTextCentered(dl, font, 12.8f * scale, ImVec2(pMin.x + podW * 0.27f, pMin.y + 62.0f * scale), colRGBA(242, 238, 228, 250), dSpd);
        drawTextCentered(dl, font, 8.0f * scale,  ImVec2(pMin.x + podW * 0.27f, pMin.y + 73.0f * scale), colRGBA(168, 166, 158, 210), "KM/H");
        dl->AddLine(ImVec2(cxCenter, pMin.y + 56.0f * scale), ImVec2(cxCenter, pMin.y + 76.0f * scale), colRGBA(70, 72, 78, 180), 1.0f * scale);
        drawTextCentered(dl, font, 12.8f * scale, ImVec2(pMin.x + podW * 0.73f, pMin.y + 62.0f * scale),
                         d.inRedline ? colRGBA(255, 76, 58, 255) : colRGBA(242, 238, 228, 250), dRpm);
        drawTextCentered(dl, font, 8.0f * scale,  ImVec2(pMin.x + podW * 0.73f, pMin.y + 73.0f * scale), colRGBA(168, 166, 158, 210), "RPM");

        // Real warning / brake indicator row (ABS, BRK, HB — strictly telemetry-backed; NO fake check-engine light!)
        const float wY0 = pMin.y + 81.0f * scale;
        const float wY1 = pMax.y - 6.0f * scale;
        const float wPad = 7.0f * scale;
        const float wGap = 5.0f * scale;
        const float wCell = (podW - wPad * 2.0f - wGap * 2.0f) / 3.0f;
        const float wFs = 9.0f * scale;
        drawLampPill(dl, font, ImVec2(pMin.x + wPad, wY0), ImVec2(pMin.x + wPad + wCell, wY1),
                     wFs, "ABS", d.absActive, colRGBA(120, 74, 14, 240), colRGBA(255, 198, 56, 255), 3.0f * scale);
        drawLampPill(dl, font, ImVec2(pMin.x + wPad + wCell + wGap, wY0), ImVec2(pMin.x + wPad + wCell * 2.0f + wGap, wY1),
                     wFs, "BRK", d.brakeActive, colRGBA(120, 22, 18, 240), colRGBA(255, 82, 66, 255), 3.0f * scale);
        drawLampPill(dl, font, ImVec2(pMin.x + wPad + (wCell + wGap) * 2.0f, wY0), ImVec2(pMax.x - wPad, wY1),
                     wFs, "HB", d.handbrakeActive, colRGBA(128, 22, 18, 240), colRGBA(255, 82, 66, 255), 3.0f * scale);

        // Primary analog dials (shared smoothed VehicleGaugeState — identical across Chase & Free!)
        drawAnalogGauge(dl, font, speedoC, r, cfg.sweepStartDeg, cfg.sweepEndDeg,
                        cfg.maxSpeedKmh, cfg.speedMajorStepKmh, cfg.speedMinorStepKmh, 1.0f, cfg.maxSpeedKmh + 100.0f,
                        false, g.speedNeedleAngleDeg,
                        d.isReversing ? "REV" : nullptr, "KM/H",
                        g.speedDisplayKmh, "%.0f");

        drawAnalogGauge(dl, font, tachoC, r, cfg.sweepStartDeg, cfg.sweepEndDeg,
                        cfg.maxRpm, 1000.0f, 250.0f, 1000.0f, cfg.redlineRpm,
                        true, g.rpmNeedleAngleDeg,
                        "X1000", "RPM",
                        g.rpmDisplay, "%.0f");
    }
}
