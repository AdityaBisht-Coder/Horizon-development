#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Audio/VehicleAudio.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace horizon;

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

    void step(VehicleAudioController& ctrl, AudioEngine& audio, const VehicleAudioInputs& in, float sec = 0.5f)
    {
        constexpr float dt = 1.0f / 60.0f;
        const int n = static_cast<int>(std::ceil(sec / dt));
        for (int i = 0; i < n; ++i) ctrl.update(audio, in, dt);
    }
}

int main()
{
    std::cout << "=== VehicleAudioTest (Phase 4 Headless Deterministic Suite) ===\n";

    AudioEngine audio;
    check(audio.initialize(true), "AudioEngine initializes cleanly in headless mode (no OS device required)");

    VehicleAudioConfig cfg = VehicleAudioConfig::defaultSportsCarConfig();
    VehicleAudioController car;
    std::string warn;
    check(car.bind(audio, cfg, &warn), "Bind VehicleAudioController (persistent voices + procedural placeholders)");

    // 1. Engine idle state
    {
        VehicleAudioInputs in{}; in.engineRpm = 900.0f; in.throttle = 0.0f; in.speedMs = 0.0f;
        step(car, audio, in);
        const auto& s = car.getState();
        check(std::string(s.activeLayerName) == "Idle" && s.engineVolume > 0.05f && s.tyreRollVolume < 0.01f,
              "1. Engine idle layer active with quiet rolling noise");
    }

    // 2. RPM-dependent pitch mapping
    {
        VehicleAudioInputs lo{}; lo.engineRpm = 1800.0f; lo.throttle = 0.5f;
        step(car, audio, lo);
        const float pLo = car.getState().enginePitch;
        VehicleAudioInputs hi{}; hi.engineRpm = 3200.0f; hi.throttle = 0.5f;
        step(car, audio, hi);
        const float pHi = car.getState().enginePitch;
        check(pHi > pLo + 0.35f, "2. RPM increases engine pitch smoothly",
              "1800rpm=" + std::to_string(pLo).substr(0, 4) + " -> 3200rpm=" + std::to_string(pHi).substr(0, 4));
    }

    // 3. RPM-dependent layer crossfading (Idle -> Low -> Mid -> High)
    {
        const float wIdleAt950 = VehicleAudioController::evaluateLayerWeight(cfg.idleLayer, 950.0f);
        const float wLowAt2400 = VehicleAudioController::evaluateLayerWeight(cfg.lowLayer, 2400.0f);
        const float wMidAt4400 = VehicleAudioController::evaluateLayerWeight(cfg.midLayer, 4400.0f);
        const float wHighAt6400 = VehicleAudioController::evaluateLayerWeight(cfg.highLayer, 6400.0f);
        const float wOverlap = VehicleAudioController::evaluateLayerWeight(cfg.lowLayer, 3200.0f)
                             + VehicleAudioController::evaluateLayerWeight(cfg.midLayer, 3200.0f);
        check(wIdleAt950 > 0.99f && wLowAt2400 > 0.99f && wMidAt4400 > 0.99f && wHighAt6400 > 0.99f && wOverlap > 0.5f,
              "3. Smooth RPM cosine layer crossfading across Idle/Low/Mid/High");
    }

    // 4 & 5. Throttle response + Acceleration vs Deceleration
    {
        VehicleAudioInputs acc{}; acc.engineRpm = 4200.0f; acc.throttle = 1.0f;
        step(car, audio, acc, 0.4f);
        const float volAcc = car.getState().engineVolume;
        const float exhAcc = car.getState().exhaustVolume;
        VehicleAudioInputs dec{}; dec.engineRpm = 4200.0f; dec.throttle = 0.0f;
        step(car, audio, dec, 0.5f);
        const float volDec = car.getState().engineVolume;
        const float exhDec = car.getState().exhaustVolume;
        check(volAcc > volDec + 0.05f && exhAcc > exhDec + 0.04f,
              "4 & 5. Throttle + accel/decel load shifts engine & exhaust volume");
    }

    // 6. Gear change events (strictly on transition, zero repeats while held!)
    {
        const std::uint32_t c0 = car.getState().gearShiftEventCount;
        VehicleAudioInputs g1{}; g1.currentGear = 1; g1.engineRpm = 3000.0f;
        step(car, audio, g1, 0.2f);
        const std::uint32_t c1 = car.getState().gearShiftEventCount;
        VehicleAudioInputs g2{}; g2.currentGear = 2; g2.engineRpm = 4500.0f;
        step(car, audio, g2, 0.2f);
        const std::uint32_t c2 = car.getState().gearShiftEventCount;
        step(car, audio, g2, 0.3f); // hold G2 -> must NOT re-trigger
        const std::uint32_t c2Hold = car.getState().gearShiftEventCount;
        check((c2 - c1) == 1 && c2Hold == c2, "6. Gear-change event fires once per actual gear transition",
              "c0=" + std::to_string(c0) + " c1=" + std::to_string(c1) + " c2=" + std::to_string(c2));
    }

    // 7. Tyre slip response (zero at grip, ramps smoothly under sliding!)
    {
        VehicleAudioInputs grip{}; grip.speedMs = 20.0f; grip.maxTractionSaturation = 0.2f; grip.surfaceType = SurfaceMaterialType::DryAsphalt;
        step(car, audio, grip, 0.4f);
        const float vGrip = car.getState().tyreScreechVolume;
        VehicleAudioInputs slide{}; slide.speedMs = 20.0f; slide.maxTractionSaturation = 1.6f; slide.surfaceType = SurfaceMaterialType::DryAsphalt;
        step(car, audio, slide, 0.5f);
        const float vSlide = car.getState().tyreScreechVolume;
        check(vGrip < 0.01f && vSlide > 0.25f, "7. Tyre screech driven by actual slip saturation (not key press)");
    }

    // 8. Surface-dependent rolling & screech scaling (Gravel louder roll, lower screech vs Asphalt)
    {
        VehicleAudioInputs asp{}; asp.speedMs = 20.0f; asp.maxTractionSaturation = 1.5f; asp.surfaceType = SurfaceMaterialType::DryAsphalt;
        step(car, audio, asp, 0.4f);
        const float aspRoll = car.getState().tyreRollVolume;
        const float aspScr = car.getState().tyreScreechVolume;
        VehicleAudioInputs grv = asp; grv.surfaceType = SurfaceMaterialType::Gravel;
        step(car, audio, grv, 0.4f);
        const float grvRoll = car.getState().tyreRollVolume;
        const float grvScr = car.getState().tyreScreechVolume;
        check(grvRoll > aspRoll && grvScr < aspScr, "8. Surface-dependent rolling & screech characteristics");
    }

    // 9. Road & wind noise speed response
    {
        VehicleAudioInputs slow{}; slow.speedMs = 4.0f;
        step(car, audio, slow, 0.5f);
        const float rSlow = car.getState().roadVolume, wSlow = car.getState().windVolume;
        VehicleAudioInputs fast{}; fast.speedMs = 42.0f;
        step(car, audio, fast, 0.5f);
        const float rFast = car.getState().roadVolume, wFast = car.getState().windVolume;
        check(rFast > rSlow + 0.08f && wFast > wSlow + 0.08f, "9. Road and wind noise scale progressively with speed");
    }

    // 10 & 11. Indicator & Hazard click synchronization (strictly from lighting blink edge!)
    {
        const std::uint32_t k0 = car.getState().indicatorClickCount;
        VehicleAudioInputs ind{}; ind.indicatorActive = true; ind.indicatorBlinkOn = true;
        car.update(audio, ind, 1.0f / 60.0f);
        car.update(audio, ind, 1.0f / 60.0f); // held ON -> no repeat!
        const std::uint32_t k1 = car.getState().indicatorClickCount;
        ind.indicatorBlinkOn = false;
        car.update(audio, ind, 1.0f / 60.0f);
        const std::uint32_t k2 = car.getState().indicatorClickCount;
        ind.indicatorActive = false;
        car.update(audio, ind, 1.0f / 60.0f);
        const std::uint32_t k3 = car.getState().indicatorClickCount;
        check((k1 - k0) == 1 && (k2 - k1) == 1 && k3 == k2, "10 & 11. Indicator/hazard clicks fire cleanly on blink edges");
    }

    // 12 & 13. Missing audio assets & invalid .hvaudio config handled safely
    {
        VehicleAudioConfig missCfg;
        missCfg.enableProceduralFallback = false;
        missCfg.tyreRollPath = "nonexistent_missing_audio_file.wav";
        VehicleAudioController missCtrl;
        std::string w;
        const bool okBind = missCtrl.bind(audio, missCfg, &w);
        const bool caughtMiss = missCtrl.getState().missingResourceCount > 0;
        missCtrl.unbind(audio);

        VehicleAudioConfig badCfg;
        std::string err;
        const bool rejected = !badCfg.loadFromFile("missing_config.hvaudio", &err);
        const auto tmpPath = (std::filesystem::temp_directory_path() / "horizon_test_veh.hvaudio").string();
        const bool saved = cfg.saveToFile(tmpPath, &err);
        VehicleAudioConfig loaded;
        const bool loadedOk = loaded.loadFromFile(tmpPath, &err);
        std::filesystem::remove(tmpPath);
        check(okBind && caughtMiss && rejected && saved && loadedOk && loaded.profileName == cfg.profileName,
              "12 & 13. Missing assets handled safely & .hvaudio save/load round-trip");
    }

    // 14. Real PCM stereo mixing check (non-silent, zero clipping, zero NaN!)
    {
        VehicleAudioInputs drive{}; drive.engineRpm = 4200.0f; drive.throttle = 0.85f; drive.speedMs = 24.0f;
        step(car, audio, drive, 0.3f);
        std::vector<float> buf(44100u / 10u * 2u, 0.0f); // 100 ms stereo
        audio.mixStereoFrames(buf.data(), buf.size() / 2u);
        float peak = 0.0f;
        bool finite = true;
        for (float s : buf) { if (!std::isfinite(s)) finite = false; peak = std::max(peak, std::fabs(s)); }
        check(finite && peak > 0.02f && peak <= 1.001f, "14. Real PCM mix produces clean non-silent audio (no clip/NaN)",
              "peak=" + std::to_string(peak).substr(0, 5));
    }

    // 15. Multiple concurrent vehicle instances + clean shutdown/no leaked voices
    {
        VehicleAudioController car2;
        const bool ok2 = car2.bind(audio, cfg);
        car2.update(audio, VehicleAudioInputs{}, 1.0f / 60.0f);
        const std::size_t voicesTwo = audio.getActiveVoiceCount();
        const std::size_t loops1 = car.getState().activeVoiceCount;
        const std::size_t loops2 = car2.getState().activeVoiceCount;
        car2.unbind(audio);
        car.unbind(audio);
        // Drain all remaining short one-shot SFX voices (shift / indicator / 0.55s engine start)
        std::vector<float> drain(44100u * 2u, 0.0f);
        audio.mixStereoFrames(drain.data(), drain.size() / 2u);
        const std::size_t voicesAfter = audio.getActiveVoiceCount();
        check(ok2 && voicesTwo >= 18 && loops1 == 9 && loops2 == 9 && car.getState().activeVoiceCount == 0 &&
              car2.getState().activeVoiceCount == 0 && voicesAfter == 0,
              "15. Multiple vehicle instances & zero leaked voices on unbind",
              "twoVehVoices=" + std::to_string(voicesTwo) + " loops=" + std::to_string(loops1) + "+" + std::to_string(loops2) +
              " after=" + std::to_string(voicesAfter));
    }

    // 16. Frame-rate independence (30 vs 120 FPS smoothing) + CPU update benchmark
    {
        VehicleAudioController a30, a120;
        a30.bind(audio, cfg);
        a120.bind(audio, cfg);
        VehicleAudioInputs in{}; in.engineRpm = 5200.0f; in.throttle = 0.9f; in.speedMs = 30.0f;
        for (int i = 0; i < 30; ++i) a30.update(audio, in, 1.0f / 30.0f);
        for (int i = 0; i < 120; ++i) a120.update(audio, in, 1.0f / 120.0f);
        const float rpmDiff = std::fabs(a30.getState().smoothedRpm - a120.getState().smoothedRpm);

        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10000; ++i) a120.update(audio, in, 1.0f / 120.0f);
        const double usPerCall = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 10000.0;
        a30.unbind(audio);
        a120.unbind(audio);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << "rpmDiff=" << rpmDiff << " | cpu=" << usPerCall << " us/update";
        check(rpmDiff < 1.0f && usPerCall < 150.0, "16. Frame-rate independence & low CPU overhead", oss.str());
    }

    audio.shutdown();
    std::cout << "=== VehicleAudioTest Result: " << gPassed << "/" << (gPassed + gFailed) << " PASSED ===\n";
    return gFailed == 0 ? 0 : 1;
}
