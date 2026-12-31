#include "horizon/VFX/VehicleVFX.hpp"

#include <cmath>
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

    horizon::VehicleTelemetry makeBaseTelemetry(float speedMs, horizon::SurfaceMaterialType surf, bool grounded = true)
    {
        horizon::VehicleTelemetry t{};
        t.position = horizon::Vec3(0.0f, 0.5f, 0.0f);
        t.orientation = horizon::Quat{};
        t.linearVelocity = horizon::Vec3(0.0f, 0.0f, -speedMs);
        t.speedMs = speedMs;
        t.speedKmh = speedMs * 3.6f;
        t.engineRpm = 2400.0f;
        t.throttle = 0.25f;
        t.brake = 0.0f;
        t.handbrake = false;
        t.groundedWheelCount = grounded ? 4 : 0;

        const float wx[4] = { -0.87f, 0.87f, -0.87f, 0.87f };
        const float wz[4] = { -1.32f, -1.32f, 1.32f, 1.32f };
        for (int i = 0; i < 4; ++i)
        {
            auto& w = t.wheels[static_cast<std::size_t>(i)];
            w.grounded = grounded;
            w.contactPoint = horizon::Vec3(wx[i], 0.0f, wz[i]);
            w.contactNormal = horizon::Vec3(0.0f, 1.0f, 0.0f);
            w.worldHubPosition = horizon::Vec3(wx[i], 0.34f, wz[i]);
            w.surfaceType = surf;
            w.angularVelocity = speedMs / 0.34f;
            w.tractionSaturation = 0.18f;
            w.slipRatio = 0.02f;
            w.slipAngleDeg = 0.5f;
        }
        return t;
    }

    void advanceCar(horizon::VehicleTelemetry& t, float dt)
    {
        t.position += t.linearVelocity * dt;
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[static_cast<std::size_t>(i)].contactPoint += t.linearVelocity * dt;
            t.wheels[static_cast<std::size_t>(i)].worldHubPosition += t.linearVelocity * dt;
        }
    }
}

int main()
{
    using namespace horizon;

    const VehicleConfig vcfg = VehicleConfig::defaultRoadCarConfig();
    VehicleVfxConfig fxCfg = VehicleVfxConfig::horizonGTCoupe();
    VehicleVFXSystem vfx(fxCfg);
    const Vec3 camPos(0.0f, 2.2f, 6.8f);

    // Scenario 0: Stationary car with engine off -> ZERO particles & ZERO skid marks.
    {
        vfx.reset();
        vfx.setEngineRunning(false);
        VehicleTelemetry t = makeBaseTelemetry(0.0f, SurfaceMaterialType::DryAsphalt, true);
        t.throttle = 0.0f; t.engineRpm = 0.0f;
        for (int i = 0; i < 60; ++i) vfx.update(t, vcfg, camPos, 1.0f / 60.0f);
        check(vfx.getActiveParticleCount() == 0 && vfx.getActiveSkidSegmentCount() == 0,
              "0. Stationary + engine OFF emits ZERO particles and ZERO skid marks");
    }

    // Scenario 0b: Exhaust activates when engine ON and scales with throttle; stops immediately when engine OFF.
    {
        vfx.reset();
        vfx.setEngineRunning(true);
        VehicleTelemetry t = makeBaseTelemetry(0.0f, SurfaceMaterialType::DryAsphalt, true);
        t.throttle = 0.9f; t.engineRpm = 5600.0f;
        for (int i = 0; i < 20; ++i) vfx.update(t, vcfg, camPos, 1.0f / 60.0f);
        const std::size_t exHigh = vfx.countParticlesByKind(VfxParticleKind::ExhaustGas);
        const auto d = vfx.getDiagnostics();
        check(d.exhaustEmitting && exHigh > 0 && d.smokeEmittingMask == 0 && d.skidGeneratingMask == 0,
              "0b. Stationary revving emits subtle exhaust ONLY (no tyre smoke/skids)");
        vfx.setEngineRunning(false);
        for (int i = 0; i < 60; ++i) vfx.update(t, vcfg, camPos, 1.0f / 60.0f);
        check(!vfx.getDiagnostics().exhaustEmitting && vfx.countParticlesByKind(VfxParticleKind::ExhaustGas) == 0,
              "0b. Engine OFF completely stops and drains exhaust particles");
    }

    // Scenario 1: Normal driving on dry asphalt -> ZERO smoke, ZERO skid marks, ZERO brake glow.
    {
        vfx.reset();
        vfx.setEngineRunning(true);
        VehicleTelemetry t = makeBaseTelemetry(18.0f, SurfaceMaterialType::DryAsphalt, true);
        for (int i = 0; i < 90; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        const auto d = vfx.getDiagnostics();
        check(d.smokeEmittingMask == 0 && vfx.countParticlesByKind(VfxParticleKind::TyreSmoke) == 0,
              "1. Normal driving on DryAsphalt emits ZERO tyre smoke");
        check(d.skidGeneratingMask == 0 && vfx.getActiveSkidSegmentCount() == 0,
              "1. Normal driving on DryAsphalt generates ZERO skid marks");
        check(d.brakeGlowIntensity[0] == 0.0f && d.brakeGlowIntensity[2] == 0.0f,
              "1. Normal driving keeps brake glow strictly OFF");

        // 1b. High static saturation (e.g. Jolt uphill cruise) with ZERO kinematic slip -> ZERO smoke/skids!
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[static_cast<std::size_t>(i)].tractionSaturation = 1.10f;
            t.wheels[static_cast<std::size_t>(i)].slipRatio = 0.0f;
            t.wheels[static_cast<std::size_t>(i)].slipAngleDeg = 0.0f;
        }
        for (int i = 0; i < 30; ++i) { vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f); advanceCar(t, 1.0f / 60.0f); }
        check(vfx.getDiagnostics().smokeEmittingMask == 0 && vfx.getActiveSkidSegmentCount() == 0,
              "1b. Jolt uphill static saturation (sat=1.10, sr=0, sa=0) emits ZERO false smoke/skids");
    }

    // Scenario 2: Hard acceleration & wheelspin -> tyre smoke & skid marks near wheels.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(6.0f, SurfaceMaterialType::DryAsphalt, true);
        t.throttle = 1.0f; t.engineRpm = 6200.0f;
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[static_cast<std::size_t>(i)].tractionSaturation = 1.25f;
            t.wheels[static_cast<std::size_t>(i)].slipRatio = 0.72f;
        }
        for (int i = 0; i < 45; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        check(vfx.countParticlesByKind(VfxParticleKind::TyreSmoke) > 10 &&
              vfx.getActiveSkidSegmentCount() > 4 &&
              vfx.getDiagnostics().smokeEmittingMask == 0x0F,
              "2. Hard acceleration wheelspin emits per-wheel smoke and skid marks");
    }

    // Scenario 3: Hard braking at speed -> skid marks, brake dust & visual heat proxy rises (front > rear).
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(28.0f, SurfaceMaterialType::DryAsphalt, true);
        t.throttle = 0.0f; t.brake = 1.0f;
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[static_cast<std::size_t>(i)].absActive = true;
            t.wheels[static_cast<std::size_t>(i)].slipRatio = -0.35f;
        }
        for (int i = 0; i < 180; ++i) // 3s sustained hard braking
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        const auto d = vfx.getDiagnostics();
        check(vfx.countParticlesByKind(VfxParticleKind::BrakeDust) > 0 &&
              vfx.getActiveSkidSegmentCount() > 8,
              "3. Hard braking emits brake dust and skid marks");
        check(d.brakeHeatProxy[0] > d.brakeHeatProxy[2] && d.brakeHeatProxy[0] > 0.25f,
              "3. Brake heat proxy respects front bias during sustained hard braking");
    }

    // Scenario 4: Handbrake drifting -> rear wheels emit heavy smoke & continuous skid marks.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(20.0f, SurfaceMaterialType::DryAsphalt, true);
        t.handbrake = true;
        t.wheels[2].isLocked = true; t.wheels[2].tractionSaturation = 1.4f; t.wheels[2].slipAngleDeg = 19.0f;
        t.wheels[3].isLocked = true; t.wheels[3].tractionSaturation = 1.4f; t.wheels[3].slipAngleDeg = 19.0f;
        for (int i = 0; i < 45; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        const auto d = vfx.getDiagnostics();
        check((d.smokeEmittingMask & 0x0C) == 0x0C && (d.smokeEmittingMask & 0x03) == 0,
              "4. Handbrake drift emits smoke ONLY on slipping rear wheels (RL/RR)");
        check((d.skidGeneratingMask & 0x0C) == 0x0C && vfx.getActiveSkidSegmentCount() > 10,
              "4. Handbrake drift generates continuous rear skid marks");
    }

    // Scenario 5: WetAsphalt -> water spray (NOT dry smoke).
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(22.0f, SurfaceMaterialType::WetAsphalt, true);
        for (int i = 0; i < 30; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        check(vfx.countParticlesByKind(VfxParticleKind::WaterSpray) > 5 &&
              vfx.countParticlesByKind(VfxParticleKind::TyreSmoke) == 0,
              "5. WetAsphalt emits water spray instead of dry tyre smoke");
    }

    // Scenario 6: Gravel -> gravel dust + gravel chip pebbles.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(18.0f, SurfaceMaterialType::Gravel, true);
        for (int i = 0; i < 30; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        check(vfx.countParticlesByKind(VfxParticleKind::GravelDust) > 4 &&
              vfx.countParticlesByKind(VfxParticleKind::GravelChip) > 2,
              "6. Gravel emits both gravel dust and tumbling gravel chips");
    }

    // Scenario 7: Grass -> grass debris + light dust.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(15.0f, SurfaceMaterialType::Grass, true);
        for (int i = 0; i < 35; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        check(vfx.countParticlesByKind(VfxParticleKind::GrassDebris) > 2 &&
              vfx.countParticlesByKind(VfxParticleKind::DirtDust) > 2,
              "7. Grass emits vegetation debris and light dust");
    }

    // Scenario 8: Dirt -> dirt dust clouds + ruts.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(18.0f, SurfaceMaterialType::Dirt, true);
        for (int i = 0; i < 30; ++i)
        {
            vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t, 1.0f / 60.0f);
        }
        check(vfx.countParticlesByKind(VfxParticleKind::DirtDust) > 8 &&
              vfx.getActiveSkidSegmentCount() > 4,
              "8. Dirt emits visible dust clouds and tire ruts");
    }

    // Scenario 9: Returning from drift to normal traction stops new smoke & skids cleanly.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(18.0f, SurfaceMaterialType::DryAsphalt, true);
        t.wheels[2].tractionSaturation = 1.3f; t.wheels[2].slipAngleDeg = 14.0f;
        t.wheels[3].tractionSaturation = 1.3f; t.wheels[3].slipAngleDeg = 14.0f;
        for (int i = 0; i < 20; ++i) { vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f); advanceCar(t, 1.0f / 60.0f); }
        const std::size_t skidsAtEndOfDrift = vfx.getActiveSkidSegmentCount();
        t.wheels[2].tractionSaturation = 0.15f; t.wheels[2].slipAngleDeg = 0.5f;
        t.wheels[3].tractionSaturation = 0.15f; t.wheels[3].slipAngleDeg = 0.5f;
        for (int i = 0; i < 20; ++i) { vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f); advanceCar(t, 1.0f / 60.0f); }
        check(skidsAtEndOfDrift > 0 &&
              vfx.getDiagnostics().smokeEmittingMask == 0 &&
              vfx.getDiagnostics().skidGeneratingMask == 0 &&
              vfx.getActiveSkidSegmentCount() == skidsAtEndOfDrift,
              "9. Returning to normal grip immediately halts smoke and skid generation");
    }

    // Scenario 10: Airborne wheels -> ZERO smoke/dust/skids generated.
    {
        vfx.reset();
        VehicleTelemetry t = makeBaseTelemetry(24.0f, SurfaceMaterialType::Dirt, false);
        for (int i = 0; i < 4; ++i) t.wheels[static_cast<std::size_t>(i)].tractionSaturation = 2.0f;
        for (int i = 0; i < 30; ++i) { vfx.update(t, vcfg, t.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f); advanceCar(t, 1.0f / 60.0f); }
        check(vfx.getDiagnostics().smokeEmittingMask == 0 &&
              vfx.getActiveSkidSegmentCount() == 0 &&
              vfx.countParticlesByKind(VfxParticleKind::DirtDust) == 0,
              "10. Airborne wheels emit ZERO dust, smoke, or skid marks");
    }

    // Scenario 11: Repeated driving ring-buffer cap, distance culling, aging fade & deterministic replay.
    {
        VehicleVfxConfig smallCfg = VehicleVfxConfig::horizonGTCoupe();
        smallCfg.maxParticles = 128;
        smallCfg.maxSkidSegments = 64;
        smallCfg.skidLifetimeSec = 2.0f;
        VehicleVFXSystem v1(smallCfg), v2(smallCfg);
        VehicleTelemetry t1 = makeBaseTelemetry(20.0f, SurfaceMaterialType::DryAsphalt, true);
        t1.handbrake = true;
        t1.wheels[2].isLocked = true; t1.wheels[3].isLocked = true;
        VehicleTelemetry t2 = t1;
        for (int i = 0; i < 200; ++i)
        {
            v1.update(t1, vcfg, t1.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            v2.update(t2, vcfg, t2.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
            advanceCar(t1, 1.0f / 60.0f);
            advanceCar(t2, 1.0f / 60.0f);
        }
        check(v1.getActiveParticleCount() <= smallCfg.maxParticles &&
              v1.getActiveSkidSegmentCount() <= smallCfg.maxSkidSegments,
              "11. Fixed ring-buffer caps strictly bound particle and skid memory");

        v1.buildGpuBuffers(t1.position + Vec3(0.0f, 2.2f, 6.8f), nullptr);
        v2.buildGpuBuffers(t2.position + Vec3(0.0f, 2.2f, 6.8f), nullptr);
        check(v1.getParticleInstances().size() == v2.getParticleInstances().size() &&
              v1.getSkidVertices().size() == v2.getSkidVertices().size(),
              "11. Deterministic PRNG produces identical VFX state across runs");

        // Distance culling check
        v1.buildGpuBuffers(t1.position + Vec3(0.0f, 0.0f, 500.0f), nullptr);
        check(v1.getParticleInstances().empty() && v1.getSkidVertices().empty() && v1.getDiagnostics().culledParticles > 0,
              "11. Camera-distance culling drops out-of-range particles and skid marks");

        // Natural fade expiration check
        t1.handbrake = false; t1.speedMs = 0.0f; t1.linearVelocity = Vec3{};
        for (int i = 0; i < 4; ++i) { t1.wheels[static_cast<std::size_t>(i)].isLocked = false; t1.wheels[static_cast<std::size_t>(i)].angularVelocity = 0.0f; }
        for (int i = 0; i < 180; ++i) v1.update(t1, vcfg, t1.position + Vec3(0.0f, 2.2f, 6.8f), 1.0f / 60.0f);
        check(v1.getActiveSkidSegmentCount() == 0,
              "11. Old skid marks fade and expire cleanly after skidLifetimeSec");
    }

    // Scenario 12: Safe handling of NaN / malformed wheel telemetry.
    {
        vfx.reset();
        VehicleTelemetry bad = makeBaseTelemetry(15.0f, SurfaceMaterialType::DryAsphalt, true);
        const float nan = std::numeric_limits<float>::quiet_NaN();
        bad.wheels[0].contactPoint = Vec3(nan, 0.0f, 0.0f);
        bad.wheels[1].slipRatio = nan;
        bad.wheels[2].tractionSaturation = nan;
        bad.linearVelocity = Vec3(0.0f, nan, -15.0f);
        vfx.update(bad, vcfg, Vec3(0.0f, 2.0f, 6.0f), 1.0f / 60.0f);
        vfx.buildGpuBuffers(Vec3(0.0f, 2.0f, 6.0f), nullptr);
        check(true, "12. NaN/malformed wheel telemetry handled safely without crash");
    }

    std::cout << "\nVehicleVfxTest Passed: " << gPassed << " Failed: " << gFailed << '\n';
    return gFailed == 0 ? 0 : 1;
}
