#include "horizon/Audio/AudioBackend.hpp"
#include "horizon/Audio/BuiltInAudioBackend.hpp"
#include "horizon/Audio/FmodAudioBackend.hpp"
#include "horizon/Audio/VehicleAudio.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const std::string& label)
    {
        if (cond) { ++gPassed; std::cout << "[PASS] " << label << '\n'; }
        else { ++gFailed; std::cerr << "[FAIL] " << label << '\n'; }
    }

    // Minimal recording IAudioBackend mock for verifying backend-independent telemetry mapping
    // without requiring FMOD SDK or a physical audio device.
    class RecordingAudioBackend final : public horizon::IAudioBackend
    {
    public:
        bool initialize(const horizon::AudioBackendConfig& cfg, std::string* /*outError*/) override
        {
            masterVol = cfg.masterVolume;
            initialized = true;
            return true;
        }
        void shutdown() override { events.clear(); initialized = false; }
        bool isInitialized() const noexcept override { return initialized; }
        horizon::AudioBackendType getType() const noexcept override { return horizon::AudioBackendType::FMOD; }
        horizon::AudioBackendCapabilities getCapabilities() const noexcept override
        {
            horizon::AudioBackendCapabilities c{};
            c.compiledIn = true; c.supportsEvents = true; c.supportsBanks = true;
            c.supportsParameters = true; c.supports3D = true; c.supportsHeadless = true;
            return c;
        }
        horizon::AudioBackendDiagnostics getDiagnostics() const override
        {
            horizon::AudioBackendDiagnostics d{};
            d.backendType = horizon::AudioBackendType::FMOD;
            d.backendName = "RecordingMock";
            d.initialized = initialized;
            d.activeEvents = events.size();
            d.masterVolume = masterVol;
            d.muted = muted;
            return d;
        }
        void setMasterVolume(float v) noexcept override { masterVol = v; }
        float getMasterVolume() const noexcept override { return masterVol; }
        void setMuted(bool m) noexcept override { muted = m; }
        bool isMuted() const noexcept override { return muted; }
        void setListener(const horizon::Vec3& p, const horizon::Vec3& f, const horizon::Vec3& u, const horizon::Vec3&) noexcept override
        {
            listenerPos = p; listenerFwd = f; listenerUp = u;
        }
        bool loadBank(const std::string& p, bool, std::string*) override { loadedBanks.push_back(p); return true; }
        bool unloadBank(const std::string&) override { return true; }
        void unloadAllBanks() override { loadedBanks.clear(); }
        bool isBankLoaded(const std::string&) const override { return false; }
        bool loadClip(const std::string&, const std::string&, std::string*) override { return false; }
        horizon::AudioEventHandle createEventInstance(const std::string& path, std::string*) override
        {
            const auto h = next++;
            events[h] = path;
            createdPaths.push_back(path);
            return h;
        }
        bool startEvent(horizon::AudioEventHandle h) override { return events.count(h) > 0; }
        bool stopEvent(horizon::AudioEventHandle h, bool) override { return events.count(h) > 0; }
        bool releaseEvent(horizon::AudioEventHandle h) override { return events.erase(h) > 0; }
        bool setEventParameter(horizon::AudioEventHandle h, const std::string& name, float value) override
        {
            if (!events.count(h)) return false;
            lastParams[name] = value;
            return true;
        }
        bool setEvent3DAttributes(horizon::AudioEventHandle h, const horizon::Vec3& pos, const horizon::Vec3&) override
        {
            if (!events.count(h)) return false;
            lastPos[h] = pos;
            return true;
        }
        bool setEventVolume(horizon::AudioEventHandle h, float) override { return events.count(h) > 0; }
        bool setEventPitch(horizon::AudioEventHandle h, float) override { return events.count(h) > 0; }
        bool setEventPaused(horizon::AudioEventHandle h, bool) override { return events.count(h) > 0; }
        bool isEventPlaying(horizon::AudioEventHandle h) const noexcept override { return events.count(h) > 0; }
        horizon::AudioEventHandle playClipOrEvent(const std::string& name, float, float, bool, bool, const horizon::Vec3&, std::string*) override
        {
            oneShots.push_back(name);
            return horizon::kInvalidAudioEventHandle;
        }
        void update(float) noexcept override { ++updateCalls; }

        bool initialized = false;
        bool muted = false;
        float masterVol = 0.7f;
        horizon::Vec3 listenerPos{}, listenerFwd{}, listenerUp{};
        std::vector<std::string> loadedBanks;
        std::vector<std::string> createdPaths;
        std::vector<std::string> oneShots;
        std::map<std::string, float> lastParams;
        std::map<horizon::AudioEventHandle, std::string> events;
        std::map<horizon::AudioEventHandle, horizon::Vec3> lastPos;
        horizon::AudioEventHandle next = 1;
        int updateCalls = 0;
    };
}

int main()
{
    using namespace horizon;

    // 1. Backend parsing & availability policy
    {
        AudioBackendType t = AudioBackendType::BuiltIn;
        check(parseAudioBackendType("BuiltIn", t) && t == AudioBackendType::BuiltIn, "parse BuiltIn");
        check(parseAudioBackendType("fmod", t) && t == AudioBackendType::FMOD, "parse fmod");
        check(!parseAudioBackendType("invalid_xyz", t), "invalid backend string rejected");
        check(AudioBackendFactory::isBackendAvailable(AudioBackendType::BuiltIn), "BuiltIn always available");

        if (!FmodAudioBackend::isCompiledIn())
        {
            std::string err;
            AudioBackendConfig cfg{};
            cfg.type = AudioBackendType::FMOD;
            cfg.allowFallbackToBuiltIn = false;
            auto b = AudioBackendFactory::createWithPolicy(cfg, &err);
            check(b == nullptr && !err.empty(), "FMOD request without SDK fails explicitly (no silent fallback)");

            cfg.allowFallbackToBuiltIn = true;
            auto fb = AudioBackendFactory::createWithPolicy(cfg, &err);
            check(fb != nullptr && fb->getType() == AudioBackendType::BuiltIn, "Explicit fallback policy returns BuiltIn");
            fb->shutdown();
        }
    }

    // 2. BuiltInAudioBackend lifecycle, reinit, clip, mute/unmute, 3D, unsupported bank error
    {
        auto backend = AudioBackendFactory::create(AudioBackendType::BuiltIn);
        check(backend != nullptr, "Factory creates BuiltInAudioBackend");
        AudioBackendConfig cfg{};
        cfg.type = AudioBackendType::BuiltIn;
        cfg.headless = true;
        cfg.masterVolume = 0.65f;
        std::string err;
        check(backend->initialize(cfg, &err), "BuiltIn headless init succeeds");
        check(std::fabs(backend->getMasterVolume() - 0.65f) < 1e-4f, "BuiltIn applies master volume");
        check(!backend->loadBank("missing.bank", false, &err) && !err.empty(), "BuiltIn reports unsupported .bank clearly");

        auto ev = backend->createEventInstance("coin", &err);
        check(ev != kInvalidAudioEventHandle, "BuiltIn creates handle for built-in clip 'coin'");
        check(backend->startEvent(ev) && backend->isEventPlaying(ev), "BuiltIn starts and reports playing");
        backend->setMuted(true);
        check(backend->isMuted(), "BuiltIn mute enabled");
        backend->setMuted(false);
        check(backend->isEventPlaying(ev), "BuiltIn unmute preserves active looping voice");
        backend->setEvent3DAttributes(ev, Vec3(4.0f, 0.0f, -2.0f));
        backend->setListener(Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, -1.0f), Vec3(0.0f, 1.0f, 0.0f));
        backend->update(0.016f);
        check(backend->releaseEvent(ev) && !backend->isEventPlaying(ev), "BuiltIn releases event cleanly");

        const auto diag = backend->getDiagnostics();
        check(diag.initialized && diag.headless && diag.backendType == AudioBackendType::BuiltIn, "BuiltIn diagnostics accurate");

        backend->shutdown();
        check(!backend->isInitialized(), "BuiltIn shutdown clean");
        check(backend->initialize(cfg, &err) && backend->isInitialized(), "BuiltIn reinitialization succeeds");
        backend->shutdown();
    }

    // 3. FMOD stub error reporting when compiled with HORIZON_ENABLE_FMOD=OFF
    {
        FmodAudioBackend fmod;
        if (!FmodAudioBackend::isCompiledIn())
        {
            AudioBackendConfig cfg{};
            cfg.type = AudioBackendType::FMOD;
            cfg.headless = true;
            std::string err;
            check(!fmod.initialize(cfg, &err) && !err.empty(), "FmodAudioBackend stub returns clear error when disabled");
            check(!fmod.loadBank("Master.bank", true, &err), "FmodAudioBackend stub rejects bank load cleanly");
            check(fmod.createEventInstance(VehicleFmodEvents::kEngine, &err) == kInvalidAudioEventHandle,
                  "FmodAudioBackend stub rejects event creation cleanly");
        }
        else
        {
            // When user compiles with -DHORIZON_ENABLE_FMOD=ON, verify real headless FMOD init/shutdown/missing bank/reinit!
            AudioBackendConfig cfg{};
            cfg.type = AudioBackendType::FMOD;
            cfg.headless = true;
            cfg.masterVolume = 0.60f;
            std::string err;
            check(fmod.initialize(cfg, &err), "FMOD headless init succeeds");
            const auto d0 = fmod.getDiagnostics();
            check(d0.backendVersion.find("2.03.") == 0 || !d0.backendVersion.empty(),
                  "FMOD reports valid version string: " + d0.backendVersion);
            check(!fmod.loadBank("nonexistent_missing.bank", false, &err) && !err.empty(), "FMOD rejects missing bank");
            check(fmod.createEventInstance("event:/Invalid/Missing", &err) == kInvalidAudioEventHandle, "FMOD rejects invalid event");
            check(!fmod.setEventParameter(999999, "RPM", 2500.0f), "FMOD rejects invalid event handle parameter update");
            check(!fmod.setEvent3DAttributes(999999, Vec3(1, 2, 3)), "FMOD rejects invalid event handle 3D update");
            check(!fmod.releaseEvent(999999), "FMOD rejects invalid event handle release");
            fmod.setMuted(true);
            check(fmod.isMuted(), "FMOD mute state toggles");
            fmod.setMuted(false);
            fmod.setListener(Vec3(0, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0));
            fmod.update(0.016f);
            fmod.unloadAllBanks();
            fmod.shutdown();
            check(!fmod.isInitialized(), "FMOD shutdown clean");
            check(fmod.initialize(cfg, &err) && fmod.isInitialized(), "FMOD reinitialization succeeds");

            // Phase 4.2.2: Real HorizonDriveAudio banks & ValiantGT events (if present locally)
            namespace fs = std::filesystem;
            fs::path bankDir = "Game/Audio/FMOD/HorizonDriveAudio/Build/Desktop";
            if (!fs::is_directory(bankDir)) bankDir = "../../Game/Audio/FMOD/HorizonDriveAudio/Build/Desktop";
            if (fs::is_directory(bankDir))
            {
                const auto loadT0 = std::chrono::steady_clock::now();
                const std::string bStr = (bankDir / "Master.strings.bank").string();
                const std::string bMst = (bankDir / "Master.bank").string();
                const std::string bVeh = (bankDir / "HorizonVehicles.bank").string();
                check(fs::exists(bStr) && fs::exists(bMst) && fs::exists(bVeh),
                      "All 3 authored FMOD banks exist (Master.strings, Master, HorizonVehicles)");
                check(fmod.loadBank(bStr, true, &err) && fmod.loadBank(bMst, true, &err) && fmod.loadBank(bVeh, true, &err),
                      "Async NONBLOCKING load initiated for all 3 HorizonDriveAudio banks");

                bool allLoaded = false;
                for (int i = 0; i < 60; ++i)
                {
                    fmod.update(0.016f);
                    if (fmod.isBankLoaded(bStr) && fmod.isBankLoaded(bMst) && fmod.isBankLoaded(bVeh))
                    {
                        allLoaded = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(15));
                }
                const auto loadT1 = std::chrono::steady_clock::now();
                const double loadMs = std::chrono::duration<double, std::milli>(loadT1 - loadT0).count();
                std::cout << "[BANK] HorizonDriveAudio async load time = " << loadMs << " ms\n";
                check(allLoaded, "All 3 HorizonDriveAudio banks reached LOADED state");

                if (allLoaded)
                {
                    VehicleAudioController valCtrl;
                    VehicleAudioConfig vcfg = VehicleAudioConfig::defaultSportsCarConfig();
                    std::string warn;
                    check(valCtrl.bindBackend(fmod, vcfg, VehicleAudioEventPaths::valiantGT(), &warn),
                          "VehicleAudioController bound all ValiantGT persistent events: " + warn);
                    check(valCtrl.getState().missingResourceCount == 0,
                          "Zero missing ValiantGT continuous FMOD events");

                    // Validate one-shot events resolve cleanly
                    const char* oneShots[4] = {
                        ValiantGTFmodEvents::kStartup, ValiantGTFmodEvents::kShutdown,
                        ValiantGTFmodEvents::kGearshift, ValiantGTFmodEvents::kIndicator
                    };
                    for (const char* os : oneShots)
                    {
                        const auto h = fmod.createEventInstance(os, &err);
                        check(h != kInvalidAudioEventHandle, std::string("Resolved FMOD event: ") + os);
                        if (h != kInvalidAudioEventHandle) fmod.releaseEvent(h);
                    }

                    // Driving scenario sweep: idle -> accel -> shift -> brake -> handbrake -> skid -> gravel -> shutdown
                    VehicleAudioInputs in{};
                    in.engineOn = true; in.groundedWheelCount = 4; in.currentGear = 1;
                    in.engineRpm = 900.0f; in.speedMs = 0.0f; in.maxTractionSaturation = 0.1f;
                    in.surfaceType = SurfaceMaterialType::DryAsphalt; in.tireLoad = 0.5f;
                    fmod.setListener(Vec3(0, 1.8f, 6.0f), Vec3(0, -0.1f, -1.0f), Vec3(0, 1.0f, 0));
                    valCtrl.updateBackend(fmod, in, 0.016f);
                    fmod.update(0.016f);

                    // Full accel + shift + slip on asphalt + switch to gravel + shutdown
                    in.throttle = 1.0f; in.engineRpm = 5800.0f; in.speedMs = 34.0f; in.currentGear = 3;
                    in.maxTractionSaturation = 1.35f; in.maxWheelSlipAngleDeg = 12.0f;
                    valCtrl.updateBackend(fmod, in, 0.016f);
                    in.surfaceType = SurfaceMaterialType::Gravel; in.brake = 0.8f; in.handbrakeActive = true;
                    valCtrl.updateBackend(fmod, in, 0.016f);
                    in.engineOn = false;
                    valCtrl.updateBackend(fmod, in, 0.016f);
                    fmod.update(0.016f);

                    const auto fDiag = fmod.getDiagnostics();
                    if (fDiag.activeEvents != 5 || fDiag.errorCode != 0)
                    {
                        std::cerr << "[DIAG] activeEvents=" << fDiag.activeEvents
                                  << " errCode=" << fDiag.errorCode
                                  << " errMsg=\"" << fDiag.errorMessage << "\"\n";
                    }
                    check(fDiag.activeEvents == 5 && fDiag.errorCode == 0 &&
                          fDiag.eventCreateFailures == 0 && fDiag.eventStartFailures == 0 && fDiag.eventStopFailures == 0,
                          "All 5 ValiantGT persistent loops active with zero FMOD errors/failures");
                    valCtrl.unbindBackend(fmod);
                    check(fmod.getDiagnostics().activeEvents == 0,
                          "unbindBackend released all ValiantGT event instances cleanly");

                    // Phase 4.2.3 Regression: Extended driving sim + surface hysteresis + all 5 surfaces + gear persistence
                    {
                        VehicleAudioController extCtrl;
                        check(extCtrl.bindBackend(fmod, vcfg, VehicleAudioEventPaths::valiantGT(), &warn),
                              "4.2.3 Re-bind ValiantGT for extended driving test");
                        VehicleAudioInputs ei{};
                        ei.engineOn = true; ei.groundedWheelCount = 4; ei.currentGear = 1;
                        ei.engineRpm = 950.0f; ei.speedMs = 0.0f; ei.surfaceType = SurfaceMaterialType::DryAsphalt;
                        ei.tireLoad = 0.55f;

                        // 1) Start & stay on DryAsphalt (0) accelerating through gears 1 -> 2 -> 3
                        bool allAlive = true;
                        for (int f = 0; f < 180; ++f)
                        {
                            const float u = static_cast<float>(f) / 179.0f;
                            ei.throttle = 0.85f;
                            ei.speedMs = u * 30.0f;
                            ei.currentGear = (f < 60) ? 1 : ((f < 120) ? 2 : 3);
                            ei.engineRpm = 1400.0f + ((f % 60) / 60.0f) * 4200.0f;
                            ei.vehiclePosition = Vec3(0.0f, 0.5f, -ei.speedMs * u * 2.0f);
                            ei.vehicleVelocity = Vec3(0.0f, 0.0f, -ei.speedMs);
                            fmod.setListener(ei.vehiclePosition + Vec3(0.0f, 2.1f, 7.0f), Vec3(0, -0.1f, -1), Vec3(0, 1, 0), ei.vehicleVelocity);
                            extCtrl.updateBackend(fmod, ei, 1.0f / 60.0f);
                            fmod.update(1.0f / 60.0f);
                            if (extCtrl.getState().activeVoiceCount != 5) allAlive = false;
                        }
                        check(allAlive && extCtrl.getState().unexpectedStopRestartCount == 0,
                              "4.2.3 All 5 persistent events stay PLAYING across accel & gear shifts (0 restarts)");
                        check(extCtrl.getLastParameters().surfaceType == static_cast<int>(SurfaceMaterialType::DryAsphalt),
                              "4.2.3 DryAsphalt (0) active without dropout");

                        // 2) Single-frame chatter to Dirt must NOT flip stable surface (0.16s hysteresis!)
                        ei.surfaceType = SurfaceMaterialType::Dirt;
                        for (int f = 0; f < 4; ++f) { extCtrl.updateBackend(fmod, ei, 0.016f); }
                        check(extCtrl.getState().activeSurface == SurfaceMaterialType::DryAsphalt,
                              "4.2.3 Surface hysteresis blocks transient 64ms shoulder chatter");

                        // 3) Sustained Gravel (2), Grass (3), Dirt (4), WetAsphalt (1), DryAsphalt (0)
                        const SurfaceMaterialType seq[5] = {
                            SurfaceMaterialType::Gravel, SurfaceMaterialType::Grass,
                            SurfaceMaterialType::Dirt, SurfaceMaterialType::WetAsphalt,
                            SurfaceMaterialType::DryAsphalt
                        };
                        bool surfOk = true;
                        for (SurfaceMaterialType sf : seq)
                        {
                            ei.surfaceType = sf;
                            for (int f = 0; f < 15; ++f) { extCtrl.updateBackend(fmod, ei, 0.016f); fmod.update(0.016f); }
                            if (extCtrl.getState().activeSurface != sf ||
                                extCtrl.getLastParameters().surfaceType != static_cast<int>(sf)) surfOk = false;
                        }
                        check(surfOk, "4.2.3 Sustained transitions through Gravel/Grass/Dirt/Wet/DryAsphalt accurate");

                        // 4) Stop, brake, handbrake, shutdown & clean destruction
                        ei.throttle = 0.0f; ei.brake = 0.9f; ei.handbrakeActive = true; ei.speedMs = 0.0f;
                        ei.engineOn = false;
                        extCtrl.updateBackend(fmod, ei, 0.016f);
                        fmod.update(0.016f);
                        const auto ed = fmod.getDiagnostics();
                        check(ed.errorCode == 0 && ed.eventCreateFailures == 0 && ed.eventStartFailures == 0,
                              "4.2.3 Zero FMOD errors/failures across extended driving simulation");
                        extCtrl.unbindBackend(fmod);
                        check(fmod.getDiagnostics().activeEvents == 0,
                              "4.2.3 Clean vehicle destruction releases all event handles");
                    }

                    // Phase 4.2.4 Regression: non-orthogonal chase-cam listener, REAL voice count, audibility,
                    // bus routing, collinear/NaN safety, and idle Wind/Brakes persistence (0 restart churn).
                    {
                        VehicleAudioController diagCtrl;
                        check(diagCtrl.bindBackend(fmod, vcfg, VehicleAudioEventPaths::valiantGT(), &warn),
                              "4.2.4 Bind ValiantGT for signal-chain regression test");
                        VehicleAudioInputs di{};
                        di.engineOn = true; di.groundedWheelCount = 4; di.currentGear = 2;
                        di.engineRpm = 3800.0f; di.throttle = 0.7f; di.speedMs = 0.0f;
                        di.surfaceType = SurfaceMaterialType::DryAsphalt; di.tireLoad = 0.55f;

                        // Pump idle state first with non-orthogonal tilted chase-cam listener.
                        for (int f = 0; f < 10; ++f)
                        {
                            fmod.setListener(Vec3(0.0f, 2.15f, 6.6f), Vec3(0.0f, -0.15f, -1.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 0.0f));
                            diagCtrl.updateBackend(fmod, di, 1.0f / 60.0f);
                            fmod.update(1.0f / 60.0f);
                            std::this_thread::sleep_for(std::chrono::milliseconds(10));
                        }
                        const auto idleDiag = fmod.getDiagnostics();
                        const auto windIdle = fmod.getEventDiagnostic(diagCtrl.getBackendEventHandle(4));
                        const auto brkIdle = fmod.getEventDiagnostic(diagCtrl.getBackendEventHandle(5));
                        check(idleDiag.fmodReady && idleDiag.coreReady,
                              "4.2.4 FMOD and Core diagnostics report READY");
                        check(idleDiag.masterBusGain > 0.05f && idleDiag.vehicleBusGain > 0.05f,
                              "4.2.4 Master and Vehicles mixer buses active with non-zero gain");
                        check(windIdle.playing && brkIdle.playing && diagCtrl.getState().unexpectedStopRestartCount == 0,
                              "4.2.4 Wind and Brakes stay PLAYING at idle with 0 restart churn");

                        // Move > 100 m along -Z with tilted non-orthogonal chase-cam forward + world up (the exact Phase 4.2.4 repro!).
                        di.speedMs = 20.0f;
                        for (int f = 0; f < 40; ++f)
                        {
                            const float z = -static_cast<float>(f) * 3.0f;
                            di.vehiclePosition = Vec3(0.0f, 0.5f, z);
                            di.vehicleVelocity = Vec3(0.0f, 0.0f, -20.0f);
                            fmod.setListener(Vec3(0.0f, 2.15f, z + 6.6f), Vec3(0.0f, -0.15f, -1.0f), Vec3(0.0f, 1.0f, 0.0f), di.vehicleVelocity);
                            diagCtrl.updateBackend(fmod, di, 1.0f / 60.0f);
                            fmod.update(1.0f / 60.0f);
                            std::this_thread::sleep_for(std::chrono::milliseconds(10));
                        }
                        const auto drvDiag = fmod.getDiagnostics();
                        const auto engDrv = fmod.getEventDiagnostic(diagCtrl.getBackendEventHandle(0));
                        const auto roadDrv = fmod.getEventDiagnostic(diagCtrl.getBackendEventHandle(2));
                        std::cout << "[4.2.4] ch=" << drvDiag.activeVoices << "/" << drvDiag.realVoices
                                  << " mBus=" << drvDiag.masterBusGain << " vBus=" << drvDiag.vehicleBusGain
                                  << " ENG(st=" << engDrv.playbackState << " real=" << engDrv.realVoiceCount << " aud=" << engDrv.audibility << ")"
                                  << " ROAD(st=" << roadDrv.playbackState << " real=" << roadDrv.realVoiceCount << " aud=" << roadDrv.audibility << ")"
                                  << " restarts=" << diagCtrl.getState().unexpectedStopRestartCount << '\n';
                        check(engDrv.playing && engDrv.realKnown && engDrv.realVoiceCount > 0 && engDrv.gainKnown && engDrv.audibility > 0.05f,
                              "4.2.4 Non-orthogonal tilted chase-cam preserves Engine REAL voices and audibility > 0.05");
                        check(roadDrv.playing && roadDrv.realKnown && roadDrv.realVoiceCount > 0 && roadDrv.gainKnown && roadDrv.audibility > 0.015f,
                              "4.2.4 Non-orthogonal tilted chase-cam preserves Road (Asphalt) REAL voices and audibility > 0.015");
                        check(drvDiag.realVoices > 0 && drvDiag.errorCode == 0,
                              "4.2.4 Core realVoices > 0 with zero FMOD errors under tilted chase-cam");

                        // Verify collinear & NaN inputs are safely sanitized without collapsing audio or recording FMOD errors.
                        const float nan = std::numeric_limits<float>::quiet_NaN();
                        fmod.setListener(Vec3(0.0f, 2.0f, -110.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(nan, 0.0f, 5000.0f));
                        fmod.update(0.016f);
                        check(fmod.getDiagnostics().errorCode == 0 && fmod.getEventDiagnostic(diagCtrl.getBackendEventHandle(0)).realVoiceCount > 0,
                              "4.2.4 Collinear forward/up and NaN/huge velocity safely sanitized");

                        diagCtrl.unbindBackend(fmod);
                    }

                    // Micro-benchmark real FMOD ValiantGT update cost
                    VehicleAudioController benchCtrl;
                    benchCtrl.bindBackend(fmod, vcfg, VehicleAudioEventPaths::valiantGT(), &warn);
                    in.engineOn = true; in.handbrakeActive = false;
                    const auto bt0 = std::chrono::steady_clock::now();
                    for (int i = 0; i < 1000; ++i)
                    {
                        in.engineRpm = 1200.0f + static_cast<float>(i % 4500);
                        benchCtrl.updateBackend(fmod, in, 0.016f);
                        fmod.update(0.016f);
                    }
                    const auto bt1 = std::chrono::steady_clock::now();
                    const double fmodUpdUs = std::chrono::duration<double, std::micro>(bt1 - bt0).count() / 1000.0;
                    std::cout << "[BENCH] Real FMOD ValiantGT updateBackend+Studio.update = " << fmodUpdUs << " us/frame\n";
                    benchCtrl.unbindBackend(fmod);
                }
                fmod.unloadAllBanks();
            }
            fmod.shutdown();
        }
    }

    // 4. Backend-independent VehicleAudioController equivalence (BuiltIn vs Recording FMOD mock)
    {
        AudioEngine builtInEngine;
        builtInEngine.initialize(true);
        RecordingAudioBackend mockFmod;
        AudioBackendConfig mcfg{};
        mcfg.type = AudioBackendType::FMOD;
        mockFmod.initialize(mcfg, nullptr);

        VehicleAudioController cBuiltIn, cMock;
        const auto vcfg = VehicleAudioConfig::defaultSportsCarConfig();
        std::string w1, w2;
        check(cBuiltIn.bind(builtInEngine, vcfg, &w1), "VehicleAudio binds to BuiltIn AudioEngine");
        check(cMock.bindBackend(mockFmod, vcfg, &w2) && mockFmod.createdPaths.size() == 6,
              "VehicleAudio binds 6 continuous FMOD events via IAudioBackend");

        // Run identical telemetry: normal driving -> steer without slip -> high slip -> gear shift -> indicator ticks
        VehicleAudioInputs in{};
        in.engineRpm = 4200.0f; in.throttle = 0.75f; in.speedMs = 22.0f;
        in.currentGear = 2; in.groundedWheelCount = 4; in.surfaceType = SurfaceMaterialType::DryAsphalt;
        in.maxTractionSaturation = 0.25f; in.maxWheelSlipAngleDeg = 1.5f;
        in.indicatorActive = true; in.indicatorBlinkOn = true;
        for (int i = 0; i < 15; ++i)
        {
            cBuiltIn.update(builtInEngine, in, 0.02f);
            cMock.updateBackend(mockFmod, in, 0.02f);
        }
        const auto& p1 = cBuiltIn.getLastParameters();
        const auto& p2 = cMock.getLastParameters();
        check(std::fabs(p1.rpm - p2.rpm) < 1.0f && std::fabs(p1.throttle - p2.throttle) < 0.01f,
              "RPM & Throttle parameters match across BuiltIn and IAudioBackend");
        check(p1.screechIntensity < 0.001f && p2.screechIntensity < 0.001f,
              "Steering/normal grip alone produces ZERO tyre screech");

        // Shift gear + blink tock + real tyre slip on asphalt
        in.currentGear = 3;
        in.indicatorBlinkOn = false;
        in.maxTractionSaturation = 1.35f;
        in.maxWheelSlipAngleDeg = 14.0f;
        in.brake = 0.45f;
        for (int i = 0; i < 20; ++i)
        {
            cBuiltIn.update(builtInEngine, in, 0.02f);
            cMock.updateBackend(mockFmod, in, 0.02f);
        }
        check(cBuiltIn.getState().gearShiftEventCount == 1 && cMock.getState().gearShiftEventCount == 1,
              "Gear shift event count matches across both backends");
        check(cBuiltIn.getState().indicatorClickCount == cMock.getState().indicatorClickCount &&
              cMock.getState().indicatorClickCount >= 2,
              "Indicator clicks synced identically to Phase 3 oscillator");
        check(cBuiltIn.getLastParameters().screechIntensity > 0.2f &&
              cMock.getLastParameters().screechIntensity > 0.2f,
              "Real high tyre slip ramps screech smoothly on both backends");
        check(mockFmod.lastParams.count("RPM") && mockFmod.lastParams.count("SlipAmount") &&
              mockFmod.lastParams.count("SurfaceType") && mockFmod.lastParams.count("BrakeAmount"),
              "All required FMOD parameter names updated");

        // Surface character difference: sustained Gravel (>0.16s dwell) should reduce screech vs DryAsphalt
        const float asphaltScreech = cMock.getLastParameters().screechIntensity;
        in.surfaceType = SurfaceMaterialType::Gravel;
        for (int i = 0; i < 12; ++i) cMock.updateBackend(mockFmod, in, 0.02f);
        check(cMock.getLastParameters().screechIntensity < asphaltScreech,
              "Gravel reduces screech intensity vs DryAsphalt");

        // Micro-benchmark: measure CPU cost per update (no per-frame allocs expected)
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 5000; ++i) cBuiltIn.update(builtInEngine, in, 0.016f);
        const auto t1 = std::chrono::steady_clock::now();
        const double builtInUs = std::chrono::duration<double, std::micro>(t1 - t0).count() / 5000.0;

        const auto t2 = std::chrono::steady_clock::now();
        for (int i = 0; i < 5000; ++i) cMock.updateBackend(mockFmod, in, 0.016f);
        const auto t3 = std::chrono::steady_clock::now();
        const double mockUs = std::chrono::duration<double, std::micro>(t3 - t2).count() / 5000.0;

        std::cout << "[BENCH] VehicleAudio update: BuiltIn=" << builtInUs
                  << " us/upd | IAudioBackend(mock)=" << mockUs << " us/upd\n";
#ifdef NDEBUG
        check(builtInUs < 50.0 && mockUs < 80.0, "Per-update audio CPU overhead well under 0.1 ms (Release)");
#else
        check(builtInUs < 250.0 && mockUs < 400.0, "Per-update audio CPU overhead within Debug bounds");
#endif

        // Verify improved procedural tyre screech placeholder has controlled amplitude (no loud harsh blast)
        const auto screechNames = builtInEngine.getClipNames();
        std::string screechClipName;
        for (const auto& n : screechNames) if (n.find("screech") != std::string::npos) screechClipName = n;
        const AudioClip* sc = screechClipName.empty() ? nullptr : builtInEngine.getClip(screechClipName);
        float maxSample = 0.0f;
        if (sc)
        {
            for (auto s : sc->samples) maxSample = std::max(maxSample, std::fabs(static_cast<float>(s) / 32768.0f));
        }
        std::cout << "[SCREECH] Placeholder clip peak=" << maxSample << " (controlled < 0.45)\n";
        check(sc != nullptr && maxSample > 0.02f && maxSample < 0.45f,
              "Improved procedural tyre screech placeholder has safe controlled peak");

        cBuiltIn.unbind(builtInEngine);
        cMock.unbindBackend(mockFmod);
        builtInEngine.shutdown();
        mockFmod.shutdown();
    }

    std::cout << "\nHybridAudioBackendTest Passed: " << gPassed << " Failed: " << gFailed << '\n';
    return gFailed == 0 ? 0 : 1;
}
