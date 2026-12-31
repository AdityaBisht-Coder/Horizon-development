#include "horizon/Core/Version.hpp"
#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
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

    bool isFiniteTelemetry(const JoltVehicleTelemetry& t) noexcept
    {
        if (!t.position.isFinite() || !t.linearVelocity.isFinite() || !t.angularVelocity.isFinite()) return false;
        if (!std::isfinite(t.speedMs) || !std::isfinite(t.speedKmh) || !std::isfinite(t.engineRpm)) return false;
        for (const auto& w : t.wheels)
        {
            if (!std::isfinite(w.compression) || !std::isfinite(w.suspensionLength) ||
                !std::isfinite(w.longitudinalSlip) || !std::isfinite(w.lateralSlipDeg) ||
                !std::isfinite(w.tractionSaturation) || !std::isfinite(w.effectiveGrip) ||
                !std::isfinite(w.angularVelocity) || !std::isfinite(w.surfaceFriction))
                return false;
        }
        return true;
    }

    void settle(JoltPhysicsWorld& jw, JoltVehicle& car, const Vec3& pos = Vec3(0.0f, 0.14f, 0.0f), int steps = 180)
    {
        car.reset(pos, Quat{});
        car.setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, true });
        for (int i = 0; i < steps; ++i) jw.stepFixed(1.0f / 120.0f);
        car.setInputs(VehicleInputs{});
    }
}

int main()
{
    std::cout << "=== JoltTractionTest (Balanced Tyre Physics & Surface Upgrade, Horizon v"
              << kVersionString << ", Jolt v" << JoltPhysicsBackend::getPinnedVersion() << ") ===\n";

    // Preserve C-ABI v4 strictly
    check(kScriptingAbiVersion == 4, "ABI: C-ABI v4 preserved");

    // Surface name classifier check
    {
        SurfaceMaterialType s = SurfaceMaterialType::DryAsphalt;
        const bool okDry = classifySurfaceFromName("MountainRoad_Main", s) && s == SurfaceMaterialType::DryAsphalt;
        const bool okWet = classifySurfaceFromName("WetAsphalt_Section", s) && s == SurfaceMaterialType::WetAsphalt;
        const bool okGrv = classifySurfaceFromName("Shoulder_Gravel", s) && s == SurfaceMaterialType::Gravel;
        const bool okGrs = classifySurfaceFromName("Alpine_Grass_Field", s) && s == SurfaceMaterialType::Grass;
        const bool okNon = !classifySurfaceFromName("Guardrail_01", s);
        check(okDry && okWet && okGrv && okGrs && okNon, "Surface classifier maps road/wet/gravel/grass accurately");
    }

    JoltPhysicsBackend backend;
    std::string err;
    if (!backend.initialize({}, &err))
    {
        std::cerr << "[FATAL] JoltPhysicsBackend init failed: " << err << "\n";
        return 1;
    }

    JoltPhysicsWorld jw(backend);
    if (!jw.initialize(&err))
    {
        std::cerr << "[FATAL] JoltPhysicsWorld init failed: " << err << "\n";
        return 1;
    }

    auto floor = jw.addStaticBox(Vec3(0.0f, -1.0f, 0.0f), Vec3(1500.0f, 1.0f, 1500.0f),
                                 Quat{}, SurfaceMaterialType::DryAsphalt, 1);
    jw.optimizeBroadPhase();

    VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
    JoltVehicleExtraConfig extra{};
    extra.useRwdSportsCar = true;
    JoltVehicle* car = jw.createVehicle(cfg, extra, 10, &err);
    if (!car)
    {
        std::cerr << "[FATAL] createVehicle failed: " << err << "\n";
        return 1;
    }

    bool allFinite = true;
    auto stepCheck = [&](int n, float dt = 1.0f / 120.0f) {
        for (int i = 0; i < n; ++i)
        {
            jw.stepFixed(dt);
            if ((i % 10) == 0 && !isFiniteTelemetry(car->getTelemetry())) allFinite = false;
        }
    };

    // 1. Acceleration from rest (progressive throttle & clean grip)
    settle(jw, *car);
    float minY = 99.0f, maxY = -99.0f;
    for (int i = 0; i < 120; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const float y = car->getTelemetry().position.y;
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    }
    const auto restTel = car->getTelemetry();
    check(restTel.groundedWheelCount == 4 && (maxY - minY) < 0.005f,
          "Scenario 1a: Stationary settle stability",
          "grounded=" + std::to_string(restTel.groundedWheelCount) + "/4 osc=" + std::to_string((maxY - minY) * 1000.0f) + "mm");

    // 2. Straight-line acceleration
    car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
    float t30 = -1.0f, t60 = -1.0f, t100 = -1.0f, maxRearSlip = 0.0f;
    for (int i = 0; i < 960; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        if (!isFiniteTelemetry(t)) allFinite = false;
        if (t30 < 0.0f && t.speedKmh >= 30.0f) t30 = static_cast<float>(i + 1) / 120.0f;
        if (t60 < 0.0f && t.speedKmh >= 60.0f) t60 = static_cast<float>(i + 1) / 120.0f;
        if (t100 < 0.0f && t.speedKmh >= 100.0f) t100 = static_cast<float>(i + 1) / 120.0f;
        maxRearSlip = std::max(maxRearSlip, std::fabs(t.wheels[2].longitudinalSlip));
    }
    const auto accelTel = car->getTelemetry();
    std::ostringstream ossAcc;
    ossAcc << std::fixed << std::setprecision(2)
           << "0-30=" << t30 << "s 0-60=" << t60 << "s 0-100=" << t100 << "s end="
           << std::setprecision(1) << accelTel.speedKmh << "km/h G" << accelTel.currentGear
           << " peakRearSlip=" << std::setprecision(2) << maxRearSlip;
    check(t30 > 0.0f && t60 > 0.0f && t100 > 0.0f && accelTel.speedKmh > 105.0f && std::fabs(accelTel.position.x) < 1.5f,
          "Scenario 1b/2: Straight-line sports acceleration", ossAcc.str());

    // 3. Hard braking
    const Vec3 bStart = accelTel.position;
    const float bSpeed0 = accelTel.speedKmh;
    car->setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
    float peakBrakePitch = 0.0f;
    for (int i = 0; i < 480; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        peakBrakePitch = std::max(peakBrakePitch, std::fabs(t.orientation.toEulerDeg().x));
    }
    const auto brkTel = car->getTelemetry();
    const float brkDist = (brkTel.position - bStart).length();
    std::ostringstream ossBrk;
    ossBrk << std::fixed << std::setprecision(1) << bSpeed0 << "->" << brkTel.speedKmh
           << "km/h in " << std::setprecision(2) << brkDist << "m peakPitch=" << peakBrakePitch << "deg";
    check(brkTel.speedKmh < 3.0f && brkDist > 25.0f && brkDist < 85.0f && peakBrakePitch < 8.0f,
          "Scenario 3: Hard braking stability & distance", ossBrk.str());

    // 4. Normal cornering (maintains traction, controlled roll)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.85f, 0.0f, 0.0f, false });
    stepCheck(300); // ~2.5s accel
    const float normSpd0 = car->getTelemetry().speedKmh;
    car->setInputs(VehicleInputs{ 0.35f, 0.0f, 0.45f, false });
    float normPeakRoll = 0.0f, normMinFn = 99999.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        const Vec3 up = t.orientation.toMatrix().transformDirection(Vec3(0, 1, 0));
        const Vec3 right = t.orientation.toMatrix().transformDirection(Vec3(1, 0, 0));
        const Vec3 flatR = Vec3(right.x, 0.0f, right.z).normalized();
        normPeakRoll = std::max(normPeakRoll, std::fabs(toDegrees(std::asin(std::clamp(up.dot(flatR), -1.0f, 1.0f)))));
        for (int w = 0; w < 4; ++w) normMinFn = std::min(normMinFn, t.wheels[w].suspensionImpulse * 120.0f);
    }
    const auto normTel = car->getTelemetry();
    std::ostringstream ossN;
    ossN << std::fixed << std::setprecision(1) << "entry=" << normSpd0 << "km/h yaw=" << normTel.orientation.toEulerDeg().y
         << "deg roll=" << std::setprecision(2) << normPeakRoll << "deg minFn=" << std::setprecision(0) << normMinFn << "N";
    check(normTel.groundedWheelCount == 4 && normPeakRoll > 0.3f && normPeakRoll < 8.0f && normMinFn > 500.0f,
          "Scenario 4: Normal cornering traction & roll", ossN.str());

    // 5. Aggressive cornering (progressive slip & high lateral force without flipping)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
    stepCheck(420); // ~3.5s accel
    car->setInputs(VehicleInputs{ 0.30f, 0.0f, 0.90f, false });
    float aggPeakSat = 0.0f, aggPeakSlipDeg = 0.0f, aggPeakRoll = 0.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        for (int w = 0; w < 4; ++w)
        {
            aggPeakSat = std::max(aggPeakSat, t.wheels[w].tractionSaturation);
            aggPeakSlipDeg = std::max(aggPeakSlipDeg, std::fabs(t.wheels[w].lateralSlipDeg));
        }
        const Vec3 up = t.orientation.toMatrix().transformDirection(Vec3(0, 1, 0));
        const Vec3 right = t.orientation.toMatrix().transformDirection(Vec3(1, 0, 0));
        const Vec3 flatR = Vec3(right.x, 0.0f, right.z).normalized();
        aggPeakRoll = std::max(aggPeakRoll, std::fabs(toDegrees(std::asin(std::clamp(up.dot(flatR), -1.0f, 1.0f)))));
    }
    const auto aggTel = car->getTelemetry();
    std::ostringstream ossAg;
    ossAg << std::fixed << std::setprecision(1) << "peakSlip=" << aggPeakSlipDeg << "deg peakSat="
          << std::setprecision(2) << aggPeakSat << " roll=" << aggPeakRoll << "deg grounded=" << aggTel.groundedWheelCount << "/4";
    check(aggPeakSlipDeg > 3.0f && aggPeakRoll < 12.0f && aggTel.groundedWheelCount >= 3,
          "Scenario 5: Aggressive cornering stays controllable", ossAg.str());

    // 6. Excessive throttle while turning (natural rear slip > front or elevated yaw rate)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
    stepCheck(240);
    car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.85f, false });
    float peakYawRate = 0.0f, peakRearSat = 0.0f;
    for (int i = 0; i < 240; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        peakYawRate = std::max(peakYawRate, std::fabs(t.angularVelocity.y));
        peakRearSat = std::max(peakRearSat, std::max(t.wheels[2].tractionSaturation, t.wheels[3].tractionSaturation));
    }
    std::ostringstream ossPow;
    ossPow << std::fixed << std::setprecision(2) << "peakYawRate=" << peakYawRate << "rad/s peakRearSat=" << peakRearSat;
    check(peakYawRate > 0.35f && peakRearSat > 0.50f,
          "Scenario 6: Excessive throttle while turning induces controlled slip", ossPow.str());

    // 7. Traction recovery (release throttle & straighten wheel -> yaw rate & slip decay smoothly)
    car->setInputs(VehicleInputs{ 0.0f, 0.0f, 0.0f, false });
    stepCheck(240); // 2.0 s coast straight
    const auto recTel = car->getTelemetry();
    const float postYawRate = std::fabs(recTel.angularVelocity.y);
    const float postSlip = std::fabs(recTel.wheels[2].lateralSlipDeg);
    std::ostringstream ossRec;
    ossRec << std::fixed << std::setprecision(2) << "yawRate " << peakYawRate << "->" << postYawRate
           << "rad/s rearSlipDeg=" << postSlip << " effGrip=" << recTel.wheels[2].effectiveGrip;
    check(postYawRate < 0.15f && postSlip < 4.0f && recTel.wheels[2].effectiveGrip > 0.85f,
          "Scenario 7: Smooth traction recovery after slide", ossRec.str());

    // 8. Road surface hierarchy (Dry Asphalt > Wet Asphalt > Gravel > Grass)
    auto measure3sAccel = [&](SurfaceMaterialType mat) -> float {
        car->setSurfaceFrictionOverride(surfaceMaterialFriction(mat));
        settle(jw, *car);
        car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
        stepCheck(360);
        return car->getTelemetry().speedKmh;
    };
    const float sDry = measure3sAccel(SurfaceMaterialType::DryAsphalt);
    const float sWet = measure3sAccel(SurfaceMaterialType::WetAsphalt);
    const float sGrv = measure3sAccel(SurfaceMaterialType::Gravel);
    const float sGrs = measure3sAccel(SurfaceMaterialType::Grass);
    car->setSurfaceFrictionOverride(-1.0f);
    std::ostringstream ossSurf;
    ossSurf << std::fixed << std::setprecision(1)
            << "Dry=" << sDry << " Wet=" << sWet << " Gravel=" << sGrv << " Grass=" << sGrs << " km/h";
    check(sDry > sWet && sWet >= sGrv && sGrv >= sGrs && (sDry - sGrs) > 12.0f,
          "Scenario 8: Linear surface friction hierarchy (Dry > Wet > Gravel > Grass)", ossSurf.str());

    // 9. Suspension stability over uneven bumps
    jw.removeBody(floor);
    std::vector<JoltRigidBodyHandle> bumps;
    auto baseFloor = jw.addStaticBox(Vec3(0.0f, -1.0f, 0.0f), Vec3(600.0f, 1.0f, 600.0f), Quat{}, SurfaceMaterialType::DryAsphalt, 2);
    for (int i = 0; i < 6; ++i)
    {
        const float z = -14.0f - static_cast<float>(i) * 9.0f;
        const float h = (i % 2 == 0) ? 0.055f : 0.08f;
        bumps.push_back(jw.addStaticBox(Vec3(0.0f, h * 0.5f - 0.01f, z), Vec3(6.0f, h * 0.5f, 0.85f), Quat{}, SurfaceMaterialType::DryAsphalt, 30 + i));
    }
    jw.optimizeBroadPhase();
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.72f, 0.0f, 0.0f, false });
    float bumpMaxY = -99.0f, bumpMinComp = 99.0f, bumpMaxComp = -99.0f;
    for (int i = 0; i < 600; ++i)
    {
        jw.stepFixed(1.0f / 120.0f);
        const auto t = car->getTelemetry();
        bumpMaxY = std::max(bumpMaxY, t.position.y);
        for (int w = 0; w < 4; ++w)
        {
            bumpMinComp = std::min(bumpMinComp, t.wheels[w].compression);
            bumpMaxComp = std::max(bumpMaxComp, t.wheels[w].compression);
        }
    }
    const auto bumpEnd = car->getTelemetry();
    for (auto& bh : bumps) jw.removeBody(bh);
    std::ostringstream ossBump;
    ossBump << std::fixed << std::setprecision(3) << "maxY=" << bumpMaxY << "m compRange="
            << (bumpMaxComp - bumpMinComp) * 1000.0f << "mm grounded=" << bumpEnd.groundedWheelCount << "/4";
    check(bumpMaxY < 0.65f && bumpEnd.groundedWheelCount == 4 && (bumpMaxComp - bumpMinComp) > 0.02f,
          "Scenario 9: Uneven bump suspension stability (no launch/bounce)", ossBump.str());

    // 10. Repeated acceleration & braking cycles (zero drift / NaN / teleport)
    jw.optimizeBroadPhase();
    settle(jw, *car);
    bool cycStable = true;
    for (int c = 0; c < 4; ++c)
    {
        car->setInputs(VehicleInputs{ 0.9f, 0.0f, 0.0f, false });
        stepCheck(240);
        car->setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
        stepCheck(300);
        const auto t = car->getTelemetry();
        if (!isFiniteTelemetry(t) || t.speedKmh > 6.0f || t.groundedWheelCount != 4 || std::fabs(t.position.x) > 1.0f)
            cycStable = false;
    }
    check(cycStable, "Scenario 10: 4x Accel/Brake cycles stay stable & centered");

    // 11. Determinism across varying frame rates (fixed 120 Hz accumulator: 30 FPS vs 60 FPS vs 144 FPS)
    auto runAtFps = [&](float fps) -> JoltVehicleTelemetry {
        settle(jw, *car);
        car->setInputs(VehicleInputs{ 0.85f, 0.0f, 0.25f, false });
        const float frameDt = 1.0f / fps;
        float sim = 0.0f;
        // Use exact multiple step count via jw.update accumulator
        while (sim < 2.0f - 1e-4f)
        {
            const float step = std::min(frameDt, 2.0f - sim);
            jw.update(step);
            sim += step;
        }
        return car->getTelemetry();
    };
    const auto t30fps = runAtFps(30.0f);
    const auto t60fps = runAtFps(60.0f);
    const auto t120fps = runAtFps(120.0f);
    const float diff30_120 = (t30fps.position - t120fps.position).length();
    const float diff60_120 = (t60fps.position - t120fps.position).length();
    std::ostringstream ossDet;
    ossDet << std::fixed << std::setprecision(3) << "posDiff(30 vs 120)=" << diff30_120 << "m (60 vs 120)=" << diff60_120 << "m";
    check(diff30_120 < 0.75f && diff60_120 < 0.75f, "Determinism: Fixed 120 Hz consistent across 30/60/120 FPS", ossDet.str());

    // 12. Finite telemetry guard across all scenarios
    check(allFinite, "Stability: Zero NaN/Inf telemetry values across entire suite");

    // 13. CPU update cost benchmark (6,000 fixed 120 Hz steps = 50 s sim)
    settle(jw, *car);
    car->setInputs(VehicleInputs{ 0.9f, 0.0f, 0.25f, false });
    constexpr int kBenchSteps = 6000;
    const auto tb0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kBenchSteps; ++i) jw.stepFixed(1.0f / 120.0f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tb0).count();
    const double usPerStep = (ms * 1000.0) / kBenchSteps;
    std::ostringstream ossB;
    ossB << std::fixed << std::setprecision(2) << ms << " ms for 50s sim (" << usPerStep << " us/step)";
    check(usPerStep < 250.0, "Performance: Jolt tyre physics CPU cost stays lightweight", ossB.str());

    jw.destroyVehicle(car);
    jw.removeBody(baseFloor);
    jw.shutdown();
    backend.shutdown();

    std::cout << "=== JoltTractionTest Result: " << gPassed << "/" << (gPassed + gFailed) << " PASSED ===\n";
    return gFailed == 0 ? 0 : 1;
}
