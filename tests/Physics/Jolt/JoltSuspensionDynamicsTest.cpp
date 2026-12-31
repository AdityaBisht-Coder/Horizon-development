#include "horizon/Core/Version.hpp"
#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace horizon;
using namespace horizon::jolt;

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const std::string& label, const std::string& detail = "")
    {
        if (cond)
        {
            ++gPassed;
            std::cout << "[PASS] " << label << (detail.empty() ? "" : " — " + detail) << "\n";
        }
        else
        {
            ++gFailed;
            std::cerr << "[FAIL] " << label << (detail.empty() ? "" : " — " + detail) << "\n";
        }
    }

    bool allFinite(const JoltVehicleTelemetry& t) noexcept
    {
        if (!t.position.isFinite() || !t.linearVelocity.isFinite() || !t.angularVelocity.isFinite()) return false;
        if (!std::isfinite(t.chassisRollDeg) || !std::isfinite(t.chassisPitchDeg) ||
            !std::isfinite(t.verticalVelocityMs) || !std::isfinite(t.frontLoadShare) ||
            !std::isfinite(t.rearLoadShare)) return false;
        for (const auto& w : t.wheels)
        {
            if (!std::isfinite(w.compression) || !std::isfinite(w.extension) ||
                !std::isfinite(w.compressionVelocity) || !std::isfinite(w.suspensionLength)) return false;
        }
        return true;
    }

    void settle(JoltPhysicsWorld& jw, JoltVehicle& car, const Vec3& pos = Vec3(0.0f, 0.14f, 0.0f))
    {
        car.reset(pos, Quat{});
        car.setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, true });
        for (int i = 0; i < 180; ++i) jw.stepFixed(1.0f / 120.0f);
        car.setInputs(VehicleInputs{});
    }
}

int main()
{
    std::cout << "=== JoltSuspensionDynamicsTest (Phase 2, Horizon v" << kVersionString
              << ", Jolt v" << JoltPhysicsBackend::getPinnedVersion() << ") ===\n";

    check(kScriptingAbiVersion == 4, "ABI: C-ABI v4 preserved");

    JoltPhysicsBackend backend;
    std::string err;
    if (!backend.initialize({}, &err)) return 1;
    JoltPhysicsWorld jw(backend);
    if (!jw.initialize(&err)) return 1;

    auto floor = jw.addStaticBox(Vec3(0.0f, -1.0f, 0.0f), Vec3(1200.0f, 1.0f, 1200.0f),
                                 Quat{}, SurfaceMaterialType::DryAsphalt, 1);
    jw.optimizeBroadPhase();

    VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
    JoltVehicleExtraConfig extra{};
    extra.useRwdSportsCar = true;
    extra.usePhase2Suspension = true;
    JoltVehicle* car = jw.createVehicle(cfg, extra, 10, &err);
    if (!car) return 1;

    bool finiteOk = true;
    auto checkF = [&](const JoltVehicleTelemetry& t) { if (!allFinite(t)) finiteOk = false; };

    // 1. Stationary suspension settling (balanced ride height & oscillation < 2 mm)
    settle(jw, *car);
    float minY = 99.0f, maxY = -99.0f;
    for (int i = 0; i < 180; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        minY = std::min(minY, t.position.y);
        maxY = std::max(maxY, t.position.y);
    }
    const auto rest = car->getTelemetry();
    const float restFrontLoad = rest.frontLoadShare;
    std::ostringstream oss1;
    oss1 << std::fixed << std::setprecision(3) << "y=" << rest.position.y << "m osc=" << (maxY - minY) * 1000.0f
         << "mm F/R=" << std::setprecision(1) << rest.frontLoadShare * 100.0f << "/" << rest.rearLoadShare * 100.0f << "%";
    check(rest.groundedWheelCount == 4 && (maxY - minY) < 0.002f && rest.frontLoadShare > 0.35f && rest.frontLoadShare < 0.65f,
          "1. Stationary suspension settling & F/R balance", oss1.str());

    // 2 & 8. Single bump response & post-bump recovery (rebound damping kills bounce!)
    auto singleBump = jw.addStaticBox(Vec3(0.0f, 0.0325f, -10.0f), Vec3(6.0f, 0.0425f, 0.85f),
                                      Quat{}, SurfaceMaterialType::DryAsphalt, 20);
    jw.optimizeBroadPhase();
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.75f, 0.0f, 0.0f, false });
    float peakVertVel = 0.0f, peakComp = 0.0f, maxYAfter = -99.0f;
    for (int i = 0; i < 360; ++i) // crosses z=-10m bump cleanly (~1.9s) and enters flat ground
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        peakVertVel = std::max(peakVertVel, std::fabs(t.verticalVelocityMs));
        peakComp = std::max(peakComp, std::max(t.wheels[0].compression, t.wheels[1].compression));
        maxYAfter = std::max(maxYAfter, t.position.y);
    }
    // Recovery window (flat road well past the bump)
    float recMinY = 99.0f, recMaxY = -99.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        if (i >= 120) { recMinY = std::min(recMinY, t.position.y); recMaxY = std::max(recMaxY, t.position.y); }
    }
    jw.removeBody(singleBump);
    std::ostringstream oss2;
    oss2 << std::fixed << std::setprecision(3) << "peakVy=" << peakVertVel << "m/s peakComp=" << peakComp * 1000.0f
         << "mm maxY=" << maxYAfter << "m postOsc=" << (recMaxY - recMinY) * 1000.0f << "mm";
    check(peakComp > 0.04f && peakVertVel > 0.15f && maxYAfter < 0.55f && (recMaxY - recMinY) < 0.020f,
          "2 & 8. Single bump absorption & rebound recovery", oss2.str());

    // 3. Repeated uneven road bumps (6 alternating humps)
    std::vector<JoltRigidBodyHandle> bumps;
    for (int i = 0; i < 6; ++i)
    {
        const float z = -14.0f - static_cast<float>(i) * 8.5f;
        const float h = (i % 2 == 0) ? 0.055f : 0.075f;
        bumps.push_back(jw.addStaticBox(Vec3(0.0f, h * 0.5f - 0.01f, z), Vec3(6.0f, h * 0.5f, 0.80f),
                                        Quat{}, SurfaceMaterialType::DryAsphalt, 30 + i));
    }
    jw.optimizeBroadPhase();
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.72f, 0.0f, 0.0f, false });
    float repMaxY = -99.0f, repPeakRoll = 0.0f;
    int airborneFrames = 0;
    for (int i = 0; i < 600; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        repMaxY = std::max(repMaxY, t.position.y);
        repPeakRoll = std::max(repPeakRoll, std::fabs(t.chassisRollDeg));
        if (t.groundedWheelCount < 2) ++airborneFrames;
    }
    const auto repEnd = car->getTelemetry();
    for (auto& bh : bumps) jw.removeBody(bh);
    jw.optimizeBroadPhase();
    std::ostringstream oss3;
    oss3 << std::fixed << std::setprecision(3) << "maxY=" << repMaxY << "m grounded=" << repEnd.groundedWheelCount
         << "/4 lowContactFrames=" << airborneFrames << " peakRoll=" << std::setprecision(2) << repPeakRoll << "deg";
    check(repMaxY < 0.60f && repEnd.groundedWheelCount == 4 && airborneFrames < 10,
          "3 & 9. Repeated uneven bumps & wheel contact stability", oss3.str());

    // 4 & 5. Acceleration squat (rear load > rest) & Hard braking dive (front load > rest)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
    float accelPeakRearLoad = 0.0f, accelPeakPitch = -99.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        accelPeakRearLoad = std::max(accelPeakRearLoad, t.rearLoadShare);
        accelPeakPitch = std::max(accelPeakPitch, t.chassisPitchDeg);
    }
    car->setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
    float brakePeakFrontLoad = 0.0f, brakeMinPitch = 99.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        brakePeakFrontLoad = std::max(brakePeakFrontLoad, t.frontLoadShare);
        brakeMinPitch = std::min(brakeMinPitch, t.chassisPitchDeg);
    }
    std::ostringstream oss45;
    oss45 << std::fixed << std::setprecision(1)
          << "accelRear=" << accelPeakRearLoad * 100.0f << "% (pitch=" << std::setprecision(2) << accelPeakPitch
          << "d) | brakeFront=" << std::setprecision(1) << brakePeakFrontLoad * 100.0f << "% (pitch=" << std::setprecision(2) << brakeMinPitch << "d)";
    check(accelPeakRearLoad > (1.0f - restFrontLoad) + 0.05f && accelPeakPitch > 0.25f,
          "5. Acceleration rearward load transfer (squat)", oss45.str());
    check(brakePeakFrontLoad > restFrontLoad + 0.08f && brakeMinPitch < -0.5f && brakeMinPitch > -8.0f,
          "4. Braking forward load transfer (controlled dive)", oss45.str());

    // 6. Constant-radius cornering (stable roll & outside wheel loaded)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.85f, 0.0f, 0.0f, false });
    for (int i = 0; i < 300; ++i) jw.stepFixed(1.0f / 120.0f);
    car->setInputs(VehicleInputs{ 0.40f, 0.0f, 0.65f, false });
    float cornerPeakRoll = 0.0f, cornerOuterDiff = 0.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        checkF(t);
        cornerPeakRoll = std::max(cornerPeakRoll, std::fabs(t.chassisRollDeg));
        cornerOuterDiff = std::max(cornerOuterDiff, std::fabs(t.wheels[0].compression - t.wheels[1].compression));
    }
    const auto cEnd = car->getTelemetry();
    std::ostringstream oss6;
    oss6 << std::fixed << std::setprecision(2) << "peakRoll=" << cornerPeakRoll << "deg dComp=" << cornerOuterDiff * 1000.0f
         << "mm grounded=" << cEnd.groundedWheelCount << "/4";
    check(cornerPeakRoll > 0.6f && cornerPeakRoll < 6.0f && cEnd.groundedWheelCount == 4,
          "6. Constant-radius cornering roll & ARB control", oss6.str());

    // 7. Rapid left-to-right slalom direction changes
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.80f, 0.0f, 0.0f, false });
    for (int i = 0; i < 240; ++i) jw.stepFixed(1.0f / 120.0f);
    float slalomPeakRoll = 0.0f;
    int slalomGroundedMin = 4;
    for (int p = 0; p < 4; ++p)
    {
        const float steer = (p % 2 == 0) ? 0.70f : -0.70f;
        car->setInputs(VehicleInputs{ 0.35f, 0.0f, steer, false });
        for (int i = 0; i < 90; ++i)
        {
            jw.stepFixed(1.0f / 120.0f);
            const auto t = car->getTelemetry();
            checkF(t);
            slalomPeakRoll = std::max(slalomPeakRoll, std::fabs(t.chassisRollDeg));
            slalomGroundedMin = std::min(slalomGroundedMin, t.groundedWheelCount);
        }
    }
    std::ostringstream oss7;
    oss7 << std::fixed << std::setprecision(2) << "slalomPeakRoll=" << slalomPeakRoll << "deg minGrounded=" << slalomGroundedMin << "/4";
    check(slalomPeakRoll < 8.0f && slalomGroundedMin >= 3,
          "7. Rapid left-to-right slalom stability", oss7.str());

    // 10. Repeated accel/brake cycles (release brake after stopping so auto-reverse hold doesn't trigger)
    settle(jw, *car);
    bool cycOk = true;
    for (int c = 0; c < 4; ++c)
    {
        car->setInputs(VehicleInputs{ 0.90f, 0.0f, 0.0f, false });
        for (int i = 0; i < 240; ++i) jw.stepFixed(1.0f / 120.0f);
        for (int i = 0; i < 260; ++i)
        {
            const auto cur = car->getTelemetry();
            const bool stopped = (cur.forwardSpeedMs < 0.15f);
            car->setInputs(VehicleInputs{ 0.0f, stopped ? 0.0f : 1.0f, 0.0f, stopped });
            jw.stepFixed(1.0f / 120.0f);
        }
        const auto t = car->getTelemetry();
        checkF(t);
        if (t.speedKmh > 2.0f || t.groundedWheelCount != 4) cycOk = false;
    }
    check(cycOk, "10. 4x repeated accel/brake cycles stay stable");

    // 11. Frame-rate independence (30 vs 60 vs 120 FPS fixed accumulator)
    auto runAtFps = [&](float fps) {
        settle(jw, *car);
        car->setInputs(VehicleInputs{ 0.85f, 0.0f, 0.30f, false });
        const float dt = 1.0f / fps;
        float sim = 0.0f;
        while (sim < 2.0f - 1e-4f)
        {
            const float step = std::min(dt, 2.0f - sim);
            jw.update(step);
            sim += step;
        }
        return car->getTelemetry();
    };
    const auto r30 = runAtFps(30.0f);
    const auto r60 = runAtFps(60.0f);
    const auto r120 = runAtFps(120.0f);
    const float d30 = (r30.position - r120.position).length();
    const float d60 = (r60.position - r120.position).length();
    std::ostringstream oss11;
    oss11 << std::fixed << std::setprecision(3) << "diff(30 vs 120)=" << d30 << "m diff(60 vs 120)=" << d60 << "m";
    check(d30 < 0.75f && d60 < 0.75f, "11. Frame-rate independence (30/60/120 FPS)", oss11.str());

    // 12. Zero NaN/Inf telemetry
    check(finiteOk, "12. Zero NaN/Inf physics telemetry values");

    // CPU benchmark (6,000 fixed 120 Hz steps = 50 s sim)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.90f, 0.0f, 0.25f, false });
    constexpr int kBench = 6000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kBench; ++i) jw.stepFixed(1.0f / 120.0f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::ostringstream ossB;
    ossB << std::fixed << std::setprecision(2) << ms << " ms / 50s (" << (ms * 1000.0 / kBench) << " us/step)";
    check((ms * 1000.0 / kBench) < 250.0, "Performance: Phase 2 Jolt CPU cost", ossB.str());

    jw.destroyVehicle(car);
    jw.removeBody(floor);
    jw.shutdown();
    backend.shutdown();

    std::cout << "=== JoltSuspensionDynamicsTest Result: " << gPassed << "/" << (gPassed + gFailed) << " PASSED ===\n";
    return gFailed == 0 ? 0 : 1;
}
