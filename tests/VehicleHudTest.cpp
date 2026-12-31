#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/UI/VehicleHUD.hpp"
#include "horizon/Vehicle/VehicleAssetConfig.hpp"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const std::string& label)
    {
        if (cond) { ++gPassed; std::cout << "[PASS] " << label << '\n'; }
        else { ++gFailed; std::cerr << "[FAIL] " << label << '\n'; }
    }

    bool near(float a, float b, float eps = 0.05f)
    {
        return std::isfinite(a) && std::isfinite(b) && std::fabs(a - b) <= eps;
    }

    horizon::VehicleTelemetry makeTelemetry(float speedKmh, float signedMs, float rpm, int gear,
                                            float throttle = 0.0f, float brake = 0.0f,
                                            bool handbrake = false, bool absActive = false)
    {
        horizon::VehicleTelemetry t{};
        t.speedKmh = speedKmh;
        t.speedMs = speedKmh / 3.6f;
        t.forwardSpeedMs = signedMs;
        t.engineRpm = rpm;
        t.currentGear = gear;
        t.throttle = throttle;
        t.brake = brake;
        t.handbrake = handbrake;
        t.wheels[0].absActive = absActive;
        return t;
    }
}

int main()
{
    using namespace horizon;
    namespace fs = std::filesystem;

    VehicleHUD hud;
    VehicleConfig physCfg = VehicleConfig::defaultRoadCarConfig();
    hud.configureFromVehicle(physCfg);

    // 1. SPEEDOMETER TESTS
    {
        hud.update(makeTelemetry(0.0f, 0.0f, 900.0f, 0), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(near(hud.getData().speedKmhMagnitude, 0.0f) && near(hud.getGaugeState().speedNeedleAngleDeg, -135.0f),
              "Speedometer zero speed parks needle cleanly at sweepStart (-135 deg)");

        hud.update(makeTelemetry(120.0f, 33.33f, 4100.0f, 4, 0.5f), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(near(hud.getGaugeState().speedNeedleAngleDeg, 0.0f, 0.5f),
              "Speedometer mid-range (120/240 km/h) points straight UP (0 deg)");

        hud.update(makeTelemetry(320.0f, 88.88f, 7000.0f, 6, 1.0f), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(near(hud.getGaugeState().speedNeedleAngleDeg, 135.0f, 0.5f),
              "Speedometer high/over-range speed clamps safely to sweepEnd (+135 deg)");

        hud.update(makeTelemetry(24.0f, -6.67f, 2600.0f, -1, 0.4f), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(hud.getData().isReversing && hud.getData().signedSpeedKmh < -20.0f &&
              near(hud.getData().speedKmhMagnitude, 24.0f) && std::strcmp(hud.getData().gearLabel, "R") == 0,
              "Speedometer handles reverse velocity, magnitude, and R gear cleanly");

        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        hud.update(makeTelemetry(nan, inf, nan, 1), true, {}, 0.016f);
        check(std::isfinite(hud.getGaugeState().speedNeedleAngleDeg) &&
              std::isfinite(hud.getGaugeState().rpmNeedleAngleDeg),
              "NaN/Inf telemetry inputs never produce invalid needle angles");
    }

    // 2. TACHOMETER & GEAR / INDICATOR TESTS
    {
        hud.update(makeTelemetry(0.0f, 0.0f, 900.0f, 0), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(near(hud.getData().engineRpm, 900.0f) && !hud.getData().inRedline &&
              hud.getGaugeState().rpmNeedleAngleDeg > -135.0f && hud.getGaugeState().rpmNeedleAngleDeg < -80.0f,
              "Tachometer displays real idle RPM (900) cleanly");

        hud.update(makeTelemetry(140.0f, 38.9f, 7400.0f, 3, 1.0f), true, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(hud.getData().inRedline && hud.getData().engineRpm <= hud.getConfig().maxRpm,
              "Tachometer detects real redline (>=7200 RPM) without inventing RPM");

        hud.update(makeTelemetry(0.0f, 0.0f, 900.0f, 0), false, {}, 0.016f);
        hud.snapNeedlesToTarget();
        check(near(hud.getData().engineRpm, 0.0f) && !hud.getData().engineRunning &&
              near(hud.getGaugeState().rpmNeedleAngleDeg, -135.0f),
              "Engine shutdown drops tachometer cleanly to 0 RPM");

        // Gear shift & ABS / HB / BRK indicators (and NO fake fault/park states!)
        hud.update(makeTelemetry(85.0f, 23.6f, 4500.0f, 3, 0.0f, 0.9f, false, true), true, {}, 0.016f);
        check(std::strcmp(hud.getData().gearLabel, "3") == 0 && hud.getData().absActive &&
              hud.getData().brakeActive && !hud.getData().handbrakeActive &&
              !hud.getData().hasParkGear && !hud.getData().hasFaultTelemetry,
              "Gear, real ABS/BRK active flags, and honest missing-feature flags verified");

        hud.update(makeTelemetry(10.0f, 2.7f, 1400.0f, 1, 0.0f, 0.0f, true, false), true, {}, 0.016f);
        check(hud.getData().handbrakeActive && hud.getData().brakeActive && !hud.getData().absActive,
              "Handbrake activates HB & BRK indicators without triggering false ABS");

        hud.update(makeTelemetry(50.0f, 13.8f, 3000.0f, 2, 0.0f, 0.0f, false, false), true, {}, 0.016f);
        check(!hud.getData().absActive && !hud.getData().brakeActive && !hud.getData().handbrakeActive,
              "All warnings remain OFF when vehicle is cruising cleanly");
    }

    // 3. GAUGE ANIMATION: frame-rate independence, sudden braking, invalid dt
    {
        VehicleHUD a, b;
        a.configureFromVehicle(physCfg);
        b.configureFromVehicle(physCfg);
        const auto zero = makeTelemetry(0.0f, 0.0f, 0.0f, 0);
        const auto fast = makeTelemetry(180.0f, 50.0f, 6500.0f, 4, 1.0f);
        a.update(zero, false, {}, 0.016f); a.snapNeedlesToTarget();
        b.update(zero, false, {}, 0.016f); b.snapNeedlesToTarget();

        for (int i = 0; i < 60; ++i) a.update(fast, true, {}, 1.0f / 60.0f);
        for (int i = 0; i < 15; ++i) b.update(fast, true, {}, 1.0f / 15.0f);
        check(near(a.getGaugeState().speedDisplayKmh, b.getGaugeState().speedDisplayKmh, 0.5f) &&
              near(a.getGaugeState().rpmDisplay, b.getGaugeState().rpmDisplay, 5.0f),
              "Gauge needle smoothing is strictly frame-rate independent (60 Hz vs 15 Hz)");

        // Smoothness on sudden braking (no instantaneous snap)
        const float beforeSpd = a.getGaugeState().speedDisplayKmh;
        a.update(zero, true, {}, 1.0f / 60.0f);
        check(a.getGaugeState().speedDisplayKmh < beforeSpd && a.getGaugeState().speedDisplayKmh > 20.0f,
              "Sudden braking decelerates needle smoothly without snapping");

        // Invalid delta times (negative, NaN, huge)
        const float prevAng = a.getGaugeState().speedNeedleAngleDeg;
        a.update(fast, true, {}, -1.0f);
        check(near(a.getGaugeState().speedNeedleAngleDeg, prevAng, 1e-4f),
              "Negative dt freezes needle safely without corruption");
        a.update(fast, true, {}, std::numeric_limits<float>::quiet_NaN());
        check(std::isfinite(a.getGaugeState().speedNeedleAngleDeg),
              "NaN dt handled safely without corrupting needle angle");
        a.update(fast, true, {}, 999.0f);
        check(a.getGaugeState().speedNeedleAngleDeg <= 135.01f && a.getGaugeState().speedNeedleAngleDeg >= -135.01f,
              "Huge dt spike clamps cleanly inside valid dial angle bounds");
    }

    // 4. INTERIOR V0.5 DASHBOARD TEXTURE GENERATION & NEEDLE SYNC
    {
        fs::path cfgPath = "config/vehicles/valiant_gt_v05.hvasset";
        if (!fs::exists(cfgPath)) cfgPath = "../../config/vehicles/valiant_gt_v05.hvasset";
        VehicleAssetConfig ac;
        check(ac.loadFromFile(cfgPath.string(), nullptr), "Loaded valiant_gt_v05.hvasset with dashboard node bindings");
        if (!fs::exists(ac.modelPath)) ac.modelPath = (fs::path("../..") / ac.modelPath).string();

        AssetManager assets;
        World world;
        GameObject& root = world.createObject("Car");
        VehicleVisualInstance vis;
        std::string err;
        check(VehicleAssetLoader::instantiateIntoWorld(assets, world, root.getId(), ac, vis, &err),
              "Instantiated ValiantGT_1982_v05.glb for dashboard integration test");

        VehicleHUD dHud;
        dHud.configureFromVehicle(physCfg);
        const InteriorDashboardStatus ds = dHud.installInteriorDashboard(assets, world, vis);
        check(ds.ready() && ds.fuelNeedleParked && ds.tempNeedleParked,
              "Procedural 512x512 classic dials & real V0.5 needles bound cleanly (fuel/temp parked honestly)");

        const auto spTex = assets.getTexture(VehicleHUD::kSpeedoDialTexKey);
        const auto tcTex = assets.getTexture(VehicleHUD::kTachoDialTexKey);
        check(spTex && spTex->width == 512 && spTex->height == 512 && spTex->pixels.size() == 512u * 512u * 4u &&
              tcTex && tcTex->width == 512 && tcTex->height == 512,
              "Procedural speedometer and tachometer textures valid RGBA8 512x512");

        // Verify shared gauge state drives world-space 3D needles identically (0 -> +135, 120 -> 0, 240 -> -135)
        dHud.update(makeTelemetry(120.0f, 33.3f, 4000.0f, 3), true, {}, 0.016f);
        dHud.snapNeedlesToTarget();
        dHud.syncInteriorNeedles(world, vis);
        GameObject* spN = world.findObjectById(vis.needleSpeedometerId);
        GameObject* tcN = world.findObjectById(vis.needleTachometerId);
        check(spN != nullptr && near(spN->getTransform().rotation.z, 0.0f, 0.5f) &&
              tcN != nullptr && near(tcN->getTransform().rotation.z, 0.0f, 0.5f),
              "3D V0.5 speedometer & tachometer needles match shared HUD mid-scale angle (0 deg)");

        // Verify world needle angle strictly opposes screen CW angle for correct driver-side sweep
        dHud.update(makeTelemetry(240.0f, 66.6f, 8000.0f, 5), true, {}, 0.016f);
        dHud.snapNeedlesToTarget();
        dHud.syncInteriorNeedles(world, vis);
        check(near(dHud.getGaugeState().speedNeedleAngleDeg, 135.0f, 0.5f) &&
              near(spN->getTransform().rotation.z, -135.0f, 0.5f) &&
              near(tcN->getTransform().rotation.z, -135.0f, 0.5f),
              "Full-scale screen (+135 deg CW) and 3D dashboard (-135 deg +Z CCW) needles stay locked");
    }

    std::cout << "\nVehicleHudTest Passed: " << gPassed << " Failed: " << gFailed << '\n';
    return gFailed == 0 ? 0 : 1;
}
