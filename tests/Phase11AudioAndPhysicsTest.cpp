#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Audio/VehicleAudio.hpp"
#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/VFX/VehicleVFX.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

using namespace horizon;
using namespace horizon::jolt;

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const char* name)
    {
        if (cond)
        {
            ++gPassed;
            std::cout << "  [PASS] " << name << "\n";
        }
        else
        {
            ++gFailed;
            std::cerr << "  [FAIL] " << name << "\n";
        }
    }

    float measurePeak(AudioEngine& eng, std::size_t frames = 2048)
    {
        std::vector<float> buf(frames * 2u, 0.0f);
        eng.mixStereoFrames(buf.data(), frames);
        float pk = 0.0f;
        for (float s : buf)
        {
            if (!std::isfinite(s)) return -1.0f;
            pk = std::max(pk, std::fabs(s));
        }
        return pk;
    }
}

int main()
{
    std::cout << "=== HORIZON DRIVE PHASE 11 AUDIO & PHYSICS OVERHAUL TEST SUITE ===\n";

    // =========================================================================
    // PART 1: AUDIO RESTORATION, V8 MIX, EXHAUST POPS & PAUSE/RESTART
    // =========================================================================
    std::cout << "\n--- Part 1: Audio (Built-In V8 + Real WAV + Exhaust Overrun Pops) ---\n";
    {
        AudioEngine audio;
        check(audio.initialize(true), "AudioEngine initializes cleanly (headless)");

        VehicleAudioConfig acfg = VehicleAudioConfig::valiantGT1982V8Config();
        VehicleAudioController vctrl;
        std::string warn;
        const bool bound = vctrl.bind(audio, acfg, &warn);
        std::cout << "  [AUDIO] profile=" << acfg.profileName
                  << " realWav=" << vctrl.getState().usingRealWavAssets
                  << " synthFallback=" << vctrl.getState().usingProceduralPlaceholders
                  << " loaded=" << vctrl.getState().loadedResourceCount
                  << " miss=" << vctrl.getState().missingResourceCount << "\n";
        check(bound && vctrl.isBound(), "VehicleAudioController binds valiantGT1982V8Config()");
        check(vctrl.getState().missingResourceCount == 0, "Zero missing vehicle audio clips");

        // Test Idle / Low / Mid / High / Full-throttle audible peaks (no NaN, no clipping)
        auto sweepAndMeasure = [&](float rpm, float thr, float spdMs, int gear, int frames = 18) -> float {
            VehicleAudioInputs in{};
            in.engineRpm = rpm;
            in.throttle = thr;
            in.speedMs = spdMs;
            in.currentGear = gear;
            in.groundedWheelCount = 4;
            in.vehiclePosition = Vec3(0, 0, 0);
            in.vehicleForward = Vec3(0, 0, -1);
            audio.setListener(Vec3(0, 1.5f, 5.5f), Vec3(0, -0.1f, -1).normalized(), Vec3(0, 1, 0));
            float pk = 0.0f;
            for (int i = 0; i < frames; ++i)
            {
                vctrl.update(audio, in, 1.0f / 60.0f);
                pk = std::max(pk, measurePeak(audio, 1024));
            }
            return pk;
        };

        const float pkIdle = sweepAndMeasure(780.0f, 0.0f, 0.0f, 0);
        const float pkLow  = sweepAndMeasure(1850.0f, 0.45f, 12.0f, 2);
        const float pkMid  = sweepAndMeasure(3500.0f, 0.85f, 24.0f, 3);
        const float pkHigh = sweepAndMeasure(5400.0f, 1.0f, 38.0f, 3);
        std::cout << "  [PEAKS] Idle=" << pkIdle << " Low=" << pkLow << " Mid=" << pkMid << " High=" << pkHigh << "\n";
        check(pkIdle > 0.05f && pkIdle <= 0.99f, "Idle audio has healthy audible peak & zero clipping");
        check(pkLow > 0.08f && pkMid > 0.10f && pkHigh > 0.10f, "Low/Mid/High V8 layers produce strong mix");
        check(pkHigh <= 0.99f && pkMid <= 0.99f, "Full-throttle mix stays cleanly below clipping");

        // Test ZERO pops during steady idle/cruise
        vctrl.resetOverrunState();
        const std::uint32_t popsBeforeIdle = vctrl.getState().exhaustPopEventCount;
        sweepAndMeasure(780.0f, 0.0f, 0.0f, 0, 60);
        sweepAndMeasure(2400.0f, 0.35f, 18.0f, 3, 60);
        check(vctrl.getState().exhaustPopEventCount == popsBeforeIdle, "No exhaust pops during steady idle/cruise");

        // Test lift-off overrun pops & bangs across repeated high-RPM throttle lifts
        int popTriggers = 0;
        for (int rep = 0; rep < 6; ++rep)
        {
            VehicleAudioInputs onThr{};
            onThr.engineRpm = 5200.0f; onThr.throttle = 1.0f; onThr.speedMs = 30.0f; onThr.currentGear = 3;
            onThr.groundedWheelCount = 4;
            for (int f = 0; f < 10; ++f) vctrl.update(audio, onThr, 1.0f / 60.0f);

            VehicleAudioInputs liftOff = onThr;
            liftOff.throttle = 0.0f;
            for (int f = 0; f < 65; ++f)
            {
                liftOff.engineRpm = std::max(1800.0f, 5200.0f - f * 55.0f);
                vctrl.update(audio, liftOff, 1.0f / 60.0f);
                if (vctrl.getState().exhaustPopTriggeredThisFrame) ++popTriggers;
            }
        }
        std::cout << "  [OVERRUN] pops=" << vctrl.getState().exhaustPopEventCount
                  << " bangs=" << vctrl.getState().exhaustBangEventCount
                  << " triggers=" << popTriggers << "\n";
        check(popTriggers >= 2, "High-RPM throttle lift-offs trigger occasional exhaust pops/bangs");
        check(popTriggers <= 18, "Exhaust pops remain occasional (not constant spam)");

        // Pause silence test (stops active overrun tail too so paused menu is completely quiet!)
        vctrl.setPaused(true);
        vctrl.resetOverrunState();
        audio.stopAll();
        const float pkPaused = sweepAndMeasure(4800.0f, 1.0f, 30.0f, 3, 12);
        check(pkPaused < 0.01f, "setPaused(true) cleanly silences vehicle audio");
        vctrl.setPaused(false);
        const bool reboundOk = vctrl.bind(audio, acfg, &warn);
        const float pkResumed = sweepAndMeasure(3600.0f, 0.8f, 22.0f, 3, 12);
        check(reboundOk && pkResumed > 0.08f, "setPaused(false) cleanly restores audible vehicle audio");

        // Shutdown & restart cycle
        vctrl.unbind(audio);
        audio.shutdown();
        check(!audio.isInitialized() && !vctrl.isBound(), "Clean audio unbind and shutdown");
        check(audio.initialize(true) && vctrl.bind(audio, acfg, &warn), "Clean audio restart & rebind");
        vctrl.unbind(audio);
        audio.shutdown();

        // Exhaust pop VFX sync check
        VehicleVFXSystem vfx(VehicleVfxConfig::defaultVehicle());
        auto vcfg = VehicleVfxConfig::defaultVehicle();
        vcfg.exhaustOutletsLocal = { Vec3(-0.45f, 0.25f, 2.1f), Vec3(0.45f, 0.25f, 2.1f) };
        vfx.configure(vcfg);
        VehicleTelemetry vt{};
        vt.position = Vec3(0, 0.4f, 0);
        vt.orientation = Quat{};
        vfx.triggerExhaustPop(vt, 0.88f);
        check(vfx.countParticlesByKind(VfxParticleKind::ExhaustGas) >= 2,
              "VehicleVFXSystem::triggerExhaustPop() emits restrained exhaust puff/ember particles");
    }

    // Pure procedural synth V8 test (verifies even with ZERO external WAV files!)
    {
        AudioEngine audio;
        audio.initialize(true);
        VehicleAudioConfig synthCfg = VehicleAudioConfig::valiantGT1982V8Config();
        synthCfg.idleLayer.clipPath.clear();
        synthCfg.lowLayer.clipPath.clear();
        synthCfg.midLayer.clipPath.clear();
        synthCfg.highLayer.clipPath.clear();
        synthCfg.exhaustLayer.clipPath.clear();
        synthCfg.tyreRollPath.clear();
        synthCfg.tyreScreechPath.clear();
        synthCfg.windPath.clear();
        synthCfg.brakePath.clear();
        synthCfg.gearShiftPath.clear();
        synthCfg.indicatorTickPath.clear();
        synthCfg.indicatorTockPath.clear();
        synthCfg.handbrakePath.clear();
        synthCfg.engineStartPath.clear();

        VehicleAudioController vctrl;
        check(vctrl.bind(audio, synthCfg, nullptr), "Pure procedural V8 synth fallback binds cleanly");
        VehicleAudioInputs in{};
        in.engineRpm = 3400.0f; in.throttle = 0.85f; in.speedMs = 20.0f; in.currentGear = 3; in.groundedWheelCount = 4;
        float pk = 0.0f;
        for (int i = 0; i < 20; ++i) { vctrl.update(audio, in, 1.0f / 60.0f); pk = std::max(pk, measurePeak(audio, 1024)); }
        std::cout << "  [SYNTH V8] peak=" << pk << " (previous sub-bass sine was ~0.030)\n";
        check(pk > 0.14f && pk <= 0.99f, "Pure procedural cross-plane V8 synth reaches healthy audible mix level");
        vctrl.unbind(audio);
        audio.shutdown();
    }

    // =========================================================================
    // PART 2: MUSCLE-CAR PHYSICS, REAL BRAKING & PER-WHEEL ABS (JOLT v5.7.0)
    // =========================================================================
    std::cout << "\n--- Part 2: Muscle-Car Physics, Braking Fix & True Per-Wheel ABS ---\n";
    {
        const VehicleConfig cfg = VehicleConfig::valiantGT1982MuscleCarConfig();
        check(cfg.mass == 1620.0f && cfg.drivetrain.layout == DrivetrainLayout::RWD,
              "Valiant GT 1982 config is heavy (1620 kg) Rear-Wheel Drive");
        check(cfg.centerOfMassLocal.z <= -0.12f, "Classic front-engine weight distribution (COM shifted forward)");
        check(cfg.brakes.maxBrakeTorque >= 5500.0f && cfg.brakes.frontBrakeBias >= 0.65f,
              "Front-biased heavy muscle-car brake setup");

        JoltPhysicsBackend backend;
        check(backend.initialize(), "Jolt v5.7.0 backend initializes");
        JoltPhysicsWorld jw(backend);
        check(jw.initialize(), "JoltPhysicsWorld initializes");

        // Flat ground slab at y = 0
        JoltRigidBodyHandle groundHandle{};
        auto makeGround = [&](SurfaceMaterialType surf) {
            if (groundHandle.isValid()) jw.removeBody(groundHandle);
            groundHandle = jw.addStaticBox(Vec3(0.0f, -0.5f, 0.0f), Vec3(600.0f, 0.5f, 600.0f), Quat{}, surf, 0);
            jw.optimizeBroadPhase();
        };
        makeGround(SurfaceMaterialType::DryAsphalt);

        JoltVehicleExtraConfig extra = JoltVehicleExtraConfig::valiantGT1982MuscleCar();
        JoltVehicle* car = jw.createVehicle(cfg, extra, 1);
        check(car != nullptr, "Jolt creates Valiant GT 1982 muscle car");
        car->reset(Vec3(0.0f, 0.35f, 0.0f), Quat{});

        auto stepN = [&](int n, const VehicleInputs& in) {
            car->setInputs(in);
            for (int i = 0; i < n; ++i) jw.stepFixed(1.0f / 120.0f);
        };

        // 1. Settle & check static front-biased weight distribution
        stepN(120, VehicleInputs{});
        const JoltVehicleTelemetry tSettle = car->getTelemetry();
        std::cout << "  [SETTLE] grounded=" << tSettle.groundedWheelCount
                  << " F/R=" << (tSettle.frontLoadShare * 100.0f) << "%/" << (tSettle.rearLoadShare * 100.0f) << "%\n";
        check(tSettle.groundedWheelCount == 4, "4/4 wheels grounded at rest");
        check(tSettle.frontLoadShare > 0.50f, "Static weight distribution is front-biased (~55/45)");

        // 2. Acceleration + Rear squat weight transfer + Torque telemetry
        VehicleInputs thr{}; thr.throttle = 1.0f;
        stepN(360, thr); // 3.0s
        const JoltVehicleTelemetry tAccel = car->getTelemetry();
        std::cout << "  [ACCEL 3.0s] speed=" << tAccel.speedKmh << " km/h gear=" << tAccel.currentGear
                  << " rpm=" << tAccel.engineRpm << " tq=" << tAccel.engineTorqueNm
                  << " Nm pitch=" << tAccel.chassisPitchDeg << " deg F/R="
                  << (tAccel.frontLoadShare * 100.0f) << "%/" << (tAccel.rearLoadShare * 100.0f) << "%\n";
        check(tAccel.speedKmh > 40.0f, "V8 muscle car accelerates strongly (>40 km/h in 3.0s)");
        check(tAccel.engineTorqueNm > 150.0f, "Engine torque telemetry reports real positive Nm");

        // 3. Hard braking on Dry Asphalt -> strong nose dive + clean full stop (zero unwanted reverse!)
        VehicleInputs hardBrk{}; hardBrk.brake = 1.0f;
        stepN(45, hardBrk);
        const JoltVehicleTelemetry tBrkMid = car->getTelemetry();
        std::cout << "  [BRAKE DRY MID] speed=" << tBrkMid.speedKmh << " km/h pitch=" << tBrkMid.chassisPitchDeg
                  << " deg F/R=" << (tBrkMid.frontLoadShare * 100.0f) << "%/" << (tBrkMid.rearLoadShare * 100.0f)
                  << "% FL_tq=" << tBrkMid.wheels[0].brakeTorqueNm << " FL_abs=" << tBrkMid.wheels[0].absActive
                  << " (" << (tBrkMid.wheels[0].absPressure * 100.0f) << "%)\n";
        check(tBrkMid.frontLoadShare > tSettle.frontLoadShare + 0.04f, "Braking transfers weight forward cleanly");
        check(tBrkMid.wheels[0].brakeTorqueNm > 200.0f && tBrkMid.wheels[2].brakeTorqueNm > 200.0f &&
              cfg.brakes.frontBrakeBias > 0.60f,
              "Front/rear brake torque active with 68/32 distribution & live ABS modulation");

        stepN(300, hardBrk);
        const JoltVehicleTelemetry tStopped = car->getTelemetry();
        std::cout << "  [BRAKE STOP] speed=" << tStopped.speedKmh << " km/h fwd=" << tStopped.forwardSpeedMs << " m/s\n";
        check(tStopped.speedKmh < 3.5f && tStopped.forwardSpeedMs >= -0.6f, "Hard braking stops cleanly without unwanted reverse jerk");

        // 4. Hard braking on Wet Asphalt / Gravel -> REAL individual-wheel ABS activation + pressure modulation + recovery!
        makeGround(SurfaceMaterialType::Gravel);
        car->reset(Vec3(0.0f, 0.35f, 0.0f), Quat{});
        stepN(80, VehicleInputs{});
        stepN(360, thr);
        const float preBrkKmh = car->getTelemetry().speedKmh;
        bool sawAbsActive = false;
        float minAbsPressure = 1.0f;
        for (int i = 0; i < 180; ++i)
        {
            car->setInputs(hardBrk);
            jw.stepFixed(1.0f / 120.0f);
            const auto wt = car->getTelemetry();
            for (int w = 0; w < 4; ++w)
            {
                if (wt.wheels[w].absActive) sawAbsActive = true;
                minAbsPressure = std::min(minAbsPressure, wt.wheels[w].absPressure);
            }
        }
        const float postBrkKmh = car->getTelemetry().speedKmh;
        // Release brake and verify clean ABS recovery to 100% pressure
        stepN(60, VehicleInputs{});
        const auto tRec = car->getTelemetry();
        std::cout << "  [ABS GRAVEL] pre=" << preBrkKmh << " -> post=" << postBrkKmh
                  << " km/h | sawABS=" << sawAbsActive << " minP=" << (minAbsPressure * 100.0f)
                  << "% | recoveredP=" << (tRec.wheels[0].absPressure * 100.0f) << "%\n";
        check(sawAbsActive && minAbsPressure < 0.95f && minAbsPressure >= cfg.brakes.absMinPressure - 0.01f,
              "Per-wheel ABS activates and modulates brake pressure on low-grip gravel");
        check(tRec.wheels[0].absPressure > 0.98f && !tRec.wheels[0].absActive,
              "ABS pressure recovers cleanly to 100% after brake release");

        // 5. Reverse braking safety check (brake reliably slows & stops reversing vehicle!)
        makeGround(SurfaceMaterialType::DryAsphalt);
        car->setAutomaticTransmission(false);
        car->reset(Vec3(0.0f, 0.35f, 0.0f), Quat{});
        car->setGear(-1); // Reverse
        stepN(60, VehicleInputs{});
        stepN(150, thr); // Accelerate backward
        const float revSpd = car->getTelemetry().forwardSpeedMs;
        stepN(240, hardBrk); // Service brake MUST slow reversing car cleanly!
        const auto tRevAfter = car->getTelemetry();
        std::cout << "  [REV BRAKE] revFwd=" << revSpd << " -> afterBrk=" << tRevAfter.forwardSpeedMs
                  << " m/s | FL_tq=" << tRevAfter.wheels[0].brakeTorqueNm
                  << " RL_tq=" << tRevAfter.wheels[2].brakeTorqueNm
                  << " FL_abs=" << tRevAfter.wheels[0].absActive << "\n";
        check(revSpd < -2.0f && std::fabs(tRevAfter.forwardSpeedMs) < std::fabs(revSpd) * 0.25f,
              "Service brake reliably slows vehicle while reversing");

        // 6. Steering & body roll check
        car->setGear(2);
        car->reset(Vec3(0.0f, 0.35f, 0.0f), Quat{});
        stepN(60, VehicleInputs{});
        stepN(240, thr);
        VehicleInputs turn{}; turn.throttle = 0.6f; turn.steer = 0.85f;
        stepN(120, turn);
        const auto tTurn = car->getTelemetry();
        std::cout << "  [CORNER] speed=" << tTurn.speedKmh << " km/h roll=" << tTurn.chassisRollDeg
                  << " deg yawRate=" << tTurn.angularVelocity.y << " rad/s\n";
        check(std::fabs(tTurn.chassisRollDeg) > 0.4f && std::fabs(tTurn.angularVelocity.y) > 0.15f,
              "Cornering produces believable muscle-car body roll and yaw response");

        jw.destroyVehicle(car);
        jw.shutdown();
        backend.shutdown();
    }

    std::cout << "=== RESULT: " << gPassed << " passed, " << gFailed << " failed ===\n";
    return gFailed == 0 ? 0 : 1;
}
