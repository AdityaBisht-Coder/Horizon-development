#include "horizon/Audio/FmodAudioBackend.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <unordered_map>

#ifdef HORIZON_ENABLE_FMOD
#include <fmod.hpp>
#include <fmod_errors.h>
#include <fmod_studio.hpp>
#endif

namespace horizon
{
    namespace
    {
#ifdef HORIZON_ENABLE_FMOD
        // Centralized coordinate conversion: Horizon uses right-handed Y-up (-Z forward).
        // FMOD supports right-handed coordinates natively with FMOD_INIT_3D_RIGHTHANDED.
        FMOD_VECTOR toFmodVec(const Vec3& v) noexcept
        {
            return FMOD_VECTOR{
                std::isfinite(v.x) ? v.x : 0.0f,
                std::isfinite(v.y) ? v.y : 0.0f,
                std::isfinite(v.z) ? v.z : 0.0f
            };
        }

        FMOD_VECTOR sanitizeVelocity(const Vec3& v, float maxSpeed = 120.0f) noexcept
        {
            Vec3 clean{
                std::isfinite(v.x) ? v.x : 0.0f,
                std::isfinite(v.y) ? v.y : 0.0f,
                std::isfinite(v.z) ? v.z : 0.0f
            };
            const float lenSq = clean.lengthSquared();
            const float maxSq = maxSpeed * maxSpeed;
            if (lenSq > maxSq && lenSq > 1e-8f)
            {
                const float s = maxSpeed / std::sqrt(lenSq);
                clean = Vec3(clean.x * s, clean.y * s, clean.z * s);
            }
            return FMOD_VECTOR{ clean.x, clean.y, clean.z };
        }

        Vec3 safeNormVec3(const Vec3& v, const Vec3& fallback) noexcept
        {
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) return fallback;
            const float lenSq = v.lengthSquared();
            if (!std::isfinite(lenSq) || lenSq < 1e-8f) return fallback;
            const float inv = 1.0f / std::sqrt(lenSq);
            return Vec3(v.x * inv, v.y * inv, v.z * inv);
        }

        // Gram-Schmidt orthonormalization for FMOD 3D attributes.
        // FMOD Studio 2.03.16 accepts non-orthogonal (forward, up) with FMOD_OK yet silently
        // collapses 3D audibility to 0.0 and real channels to 0 while reporting PLAYING.
        void orthonormalizeBasis(
            const Vec3& fwdIn,
            const Vec3& upIn,
            FMOD_VECTOR& outFwd,
            FMOD_VECTOR& outUp
        ) noexcept
        {
            const Vec3 f = safeNormVec3(fwdIn, Vec3(0.0f, 0.0f, -1.0f));
            Vec3 uHint = safeNormVec3(upIn, Vec3(0.0f, 1.0f, 0.0f));
            Vec3 right = f.cross(uHint);
            if (!std::isfinite(right.x) || !std::isfinite(right.y) || !std::isfinite(right.z) ||
                right.lengthSquared() < 1e-6f)
            {
                const Vec3 altUp = (std::fabs(f.y) < 0.9f) ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(0.0f, 0.0f, 1.0f);
                right = f.cross(altUp);
            }
            right = safeNormVec3(right, Vec3(1.0f, 0.0f, 0.0f));
            const Vec3 u = safeNormVec3(right.cross(f), Vec3(0.0f, 1.0f, 0.0f));
            outFwd = FMOD_VECTOR{ f.x, f.y, f.z };
            outUp = FMOD_VECTOR{ u.x, u.y, u.z };
        }

        void collectChannelGroupStats(
            FMOD::ChannelGroup* cg,
            int depth,
            int& realCount,
            int& virtCount,
            float& maxAud,
            bool& sawChannel,
            bool& rmsKnown,
            float& maxRms,
            float& maxPeak
        ) noexcept
        {
            if (!cg || depth > 4) return;

            int numCh = 0;
            if (cg->getNumChannels(&numCh) == FMOD_OK)
            {
                for (int i = 0; i < numCh; ++i)
                {
                    FMOD::Channel* ch = nullptr;
                    if (cg->getChannel(i, &ch) != FMOD_OK || !ch) continue;
                    sawChannel = true;
                    bool isVirt = false;
                    if (ch->isVirtual(&isVirt) == FMOD_OK)
                    {
                        if (isVirt) ++virtCount;
                        else ++realCount;
                    }
                    float aud = 0.0f;
                    if (ch->getAudibility(&aud) == FMOD_OK && std::isfinite(aud))
                    {
                        if (aud > maxAud) maxAud = aud;
                    }
                }
            }

            FMOD::DSP* head = nullptr;
            if (cg->getDSP(FMOD_CHANNELCONTROL_DSP_HEAD, &head) == FMOD_OK && head)
            {
                bool inEn = false, outEn = false;
                if (head->getMeteringEnabled(&inEn, &outEn) == FMOD_OK)
                {
                    if (!outEn) head->setMeteringEnabled(inEn, true);
                    FMOD_DSP_METERING_INFO outInfo{};
                    if (head->getMeteringInfo(nullptr, &outInfo) == FMOD_OK && outInfo.numchannels > 0)
                    {
                        const int nc = std::min(static_cast<int>(outInfo.numchannels), 32);
                        for (int c = 0; c < nc; ++c)
                        {
                            if (outInfo.rmslevel[c] > maxRms) maxRms = outInfo.rmslevel[c];
                            if (outInfo.peaklevel[c] > maxPeak) maxPeak = outInfo.peaklevel[c];
                        }
                        rmsKnown = true;
                    }
                }
            }

            int numGrp = 0;
            if (cg->getNumGroups(&numGrp) == FMOD_OK)
            {
                for (int g = 0; g < numGrp; ++g)
                {
                    FMOD::ChannelGroup* sub = nullptr;
                    if (cg->getGroup(g, &sub) == FMOD_OK && sub)
                    {
                        collectChannelGroupStats(sub, depth + 1, realCount, virtCount, maxAud, sawChannel, rmsKnown, maxRms, maxPeak);
                    }
                }
            }
        }
#endif
    }

    struct FmodAudioBackend::Impl
    {
        bool initialized = false;
        bool headless = false;
        bool muted = false;
        float masterVolume = 0.70f;
        float lastUpdateCpuUs = 0.0f;
        float lastUpdateIntervalMs = 0.0f;
        bool hasLastUpdateTime = false;
        std::chrono::steady_clock::time_point lastUpdateTime{};
        std::uint32_t errorCode = 0;
        std::uint32_t eventCreateFailures = 0;
        std::uint32_t eventStartFailures = 0;
        std::uint32_t eventStopFailures = 0;
        std::string errorMessage;
        std::string outputDeviceName;
        std::string versionString;

#ifdef HORIZON_ENABLE_FMOD
        FMOD::Studio::System* studioSystem = nullptr;
        FMOD::System* coreSystem = nullptr;
        FMOD::Studio::Bus* masterBus = nullptr;
        FMOD::Studio::Bus* vehiclesBus = nullptr;
        FMOD::DSP* masterMeterDsp = nullptr;
        std::unordered_map<std::string, FMOD::Studio::Bank*> banks;
        std::unordered_map<std::string, bool> bankSamplesRequested;
        std::unordered_map<std::string, FMOD::Studio::EventDescription*> descriptions;
        std::unordered_map<AudioEventHandle, FMOD::Studio::EventInstance*> instances;
        AudioEventHandle nextHandle = 1;

        void recordError(const char* stage, FMOD_RESULT res) noexcept
        {
            errorCode = static_cast<std::uint32_t>(res);
            try
            {
                errorMessage = std::string(stage) + " failed (FMOD_RESULT=" + std::to_string(res) + "): " + FMOD_ErrorString(res);
            }
            catch (...)
            {
            }
        }

        void applyMasterGain() noexcept
        {
            if (masterBus)
            {
                masterBus->setVolume(muted ? 0.0f : masterVolume);
                masterBus->setMute(muted);
            }
        }

        void refreshBuses() noexcept
        {
            if (!studioSystem) return;
            if (!masterBus) studioSystem->getBus("bus:/", &masterBus);
            if (!vehiclesBus) studioSystem->getBus("bus:/Vehicles", &vehiclesBus);
            applyMasterGain();
        }

        void enableMasterMetering() noexcept
        {
            if (!coreSystem || masterMeterDsp) return;
            FMOD::ChannelGroup* mg = nullptr;
            if (coreSystem->getMasterChannelGroup(&mg) == FMOD_OK && mg)
            {
                FMOD::DSP* head = nullptr;
                if (mg->getDSP(FMOD_CHANNELCONTROL_DSP_HEAD, &head) == FMOD_OK && head)
                {
                    if (head->setMeteringEnabled(false, true) == FMOD_OK)
                    {
                        masterMeterDsp = head;
                    }
                }
            }
        }
#endif
    };

    FmodAudioBackend::FmodAudioBackend()
        : impl(std::make_unique<Impl>())
    {
#ifndef HORIZON_ENABLE_FMOD
        impl->versionString = "Not compiled (HORIZON_ENABLE_FMOD=OFF)";
#endif
    }

    FmodAudioBackend::~FmodAudioBackend()
    {
        shutdown();
    }

    bool FmodAudioBackend::isCompiledIn() noexcept
    {
#ifdef HORIZON_ENABLE_FMOD
        return true;
#else
        return false;
#endif
    }

    bool FmodAudioBackend::initialize(const AudioBackendConfig& config, std::string* outError)
    {
        shutdown();
#ifndef HORIZON_ENABLE_FMOD
        (void)config;
        impl->errorCode = 1;
        impl->errorMessage =
            "FMOD backend is not compiled into this build. "
            "Configure CMake with -DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path>.";
        if (outError) *outError = impl->errorMessage;
        return false;
#else
        impl->headless = config.headless;
        impl->masterVolume = std::clamp(config.masterVolume, 0.0f, 1.0f);
        impl->errorCode = 0;
        impl->eventCreateFailures = 0;
        impl->eventStartFailures = 0;
        impl->eventStopFailures = 0;
        impl->errorMessage.clear();

        FMOD_RESULT res = FMOD::Studio::System::create(&impl->studioSystem);
        if (res != FMOD_OK || !impl->studioSystem)
        {
            impl->recordError("FMOD::Studio::System::create", res);
            if (outError) *outError = impl->errorMessage;
            return false;
        }

        res = impl->studioSystem->getCoreSystem(&impl->coreSystem);
        if (res != FMOD_OK || !impl->coreSystem)
        {
            impl->recordError("getCoreSystem", res);
            shutdown();
            if (outError) *outError = impl->errorMessage;
            return false;
        }

        unsigned int ver = 0;
        if (impl->coreSystem->getVersion(&ver) == FMOD_OK)
        {
            char vbuf[64] = {};
            // FMOD encodes 2.03.16 as hex 0x00020316 (product.major.minor in hex digits).
            std::snprintf(vbuf, sizeof(vbuf), "%x.%02x.%02x",
                          (ver >> 16) & 0xFFFFu, (ver >> 8) & 0xFFu, ver & 0xFFu);
            impl->versionString = vbuf;
        }

        if (config.headless)
        {
            impl->coreSystem->setOutput(FMOD_OUTPUTTYPE_NOSOUND);
            impl->outputDeviceName = "FMOD NoSound (Headless)";
        }
        else
        {
            int driverIdx = 0;
            char drvName[128] = {};
            if (impl->coreSystem->getDriver(&driverIdx) == FMOD_OK &&
                impl->coreSystem->getDriverInfo(driverIdx, drvName, sizeof(drvName), nullptr, nullptr, nullptr, nullptr) == FMOD_OK)
            {
                impl->outputDeviceName = drvName;
            }
        }

        // Low-end-friendly DSP buffer size (1024 x 4) and bounded channel count.
        impl->coreSystem->setDSPBufferSize(1024, 4);

        FMOD_STUDIO_INITFLAGS studioFlags = FMOD_STUDIO_INIT_NORMAL;
        if (config.enableLiveUpdate && !config.headless) studioFlags |= FMOD_STUDIO_INIT_LIVEUPDATE;
        const FMOD_INITFLAGS coreFlags = FMOD_INIT_NORMAL | FMOD_INIT_3D_RIGHTHANDED;

        const int maxCh = std::clamp(config.maxChannels, 16, 256);
        res = impl->studioSystem->initialize(maxCh, studioFlags, coreFlags, nullptr);
        if (res != FMOD_OK)
        {
            impl->recordError("FMOD::Studio::System::initialize", res);
            shutdown();
            if (outError) *outError = impl->errorMessage;
            return false;
        }

        if (!config.headless)
        {
            int driverIdx = 0;
            char drvName[128] = {};
            if (impl->coreSystem->getDriver(&driverIdx) == FMOD_OK &&
                impl->coreSystem->getDriverInfo(driverIdx, drvName, sizeof(drvName), nullptr, nullptr, nullptr, nullptr) == FMOD_OK)
            {
                impl->outputDeviceName = drvName;
            }
        }

        // Master bus lookup is optional if no Master.bank has been loaded yet.
        impl->refreshBuses();
        impl->enableMasterMetering();
        impl->hasLastUpdateTime = false;
        impl->lastUpdateIntervalMs = 0.0f;
        impl->initialized = true;
        return true;
#endif
    }

    void FmodAudioBackend::shutdown()
    {
#ifdef HORIZON_ENABLE_FMOD
        for (auto& [_, inst] : impl->instances)
        {
            if (inst)
            {
                inst->stop(FMOD_STUDIO_STOP_IMMEDIATE);
                inst->release();
            }
        }
        impl->instances.clear();
        impl->descriptions.clear();
        impl->masterBus = nullptr;
        impl->vehiclesBus = nullptr;
        impl->masterMeterDsp = nullptr;
        impl->hasLastUpdateTime = false;
        impl->lastUpdateIntervalMs = 0.0f;

        for (auto& [_, bank] : impl->banks)
        {
            if (bank) bank->unload();
        }
        impl->banks.clear();
        impl->bankSamplesRequested.clear();

        if (impl->studioSystem)
        {
            // Flush pending async bank/sample loads cleanly before releasing system.
            impl->studioSystem->flushCommands();
            impl->studioSystem->release();
            impl->studioSystem = nullptr;
        }
        impl->coreSystem = nullptr;
#endif
        impl->initialized = false;
    }

    bool FmodAudioBackend::isInitialized() const noexcept
    {
        return impl->initialized;
    }

    AudioBackendType FmodAudioBackend::getType() const noexcept
    {
        return AudioBackendType::FMOD;
    }

    AudioBackendCapabilities FmodAudioBackend::getCapabilities() const noexcept
    {
        AudioBackendCapabilities caps{};
        caps.compiledIn = isCompiledIn();
        caps.supportsEvents = caps.compiledIn;
        caps.supportsBanks = caps.compiledIn;
        caps.supportsParameters = caps.compiledIn;
        caps.supports3D = caps.compiledIn;
        caps.supportsAsyncBankLoad = caps.compiledIn;
        caps.supportsLiveUpdate = caps.compiledIn;
        caps.supportsHeadless = caps.compiledIn;
        return caps;
    }

    AudioBackendDiagnostics FmodAudioBackend::getDiagnostics() const
    {
        AudioBackendDiagnostics d{};
        d.backendType = AudioBackendType::FMOD;
        d.backendName = isCompiledIn() ? "FMOD Studio" : "FMOD Studio (Not Compiled)";
        d.backendVersion = impl->versionString;
        d.outputDeviceName = impl->outputDeviceName;
        d.initialized = impl->initialized;
        d.headless = impl->headless;
        d.deviceOpen = impl->initialized && !impl->headless;
        d.threadRunning = impl->initialized && !impl->headless;
        d.muted = impl->muted;
        d.masterVolume = impl->masterVolume;
        d.updateCpuUs = impl->lastUpdateCpuUs;
        d.eventCreateFailures = impl->eventCreateFailures;
        d.eventStartFailures = impl->eventStartFailures;
        d.eventStopFailures = impl->eventStopFailures;
        d.errorCode = impl->errorCode;
        d.errorMessage = impl->errorMessage;
        d.updateIntervalMs = impl->lastUpdateIntervalMs;

#ifdef HORIZON_ENABLE_FMOD
        d.fmodReady = impl->initialized && (impl->studioSystem != nullptr);
        d.coreReady = impl->initialized && (impl->coreSystem != nullptr);
        d.loadedBanks = impl->banks.size();
        d.loadedBankNames.reserve(impl->banks.size());
        for (const auto& [path, _] : impl->banks) d.loadedBankNames.push_back(path);
        d.activeEvents = impl->instances.size();
        if (impl->coreSystem && impl->initialized)
        {
            FMOD_OUTPUTTYPE outType = FMOD_OUTPUTTYPE_UNKNOWN;
            if (impl->coreSystem->getOutput(&outType) == FMOD_OK)
            {
                d.outputReady = !impl->headless &&
                                outType != FMOD_OUTPUTTYPE_NOSOUND &&
                                outType != FMOD_OUTPUTTYPE_UNKNOWN;
            }
            int ch = 0, realCh = 0;
            if (impl->coreSystem->getChannelsPlaying(&ch, &realCh) == FMOD_OK)
            {
                const int tot = std::max(0, ch);
                const int rl = std::max(0, realCh);
                d.activeVoices = static_cast<std::size_t>(tot);
                d.playingVoices = static_cast<std::size_t>(rl);
                d.realVoices = static_cast<std::size_t>(rl);
                d.virtualVoices = static_cast<std::size_t>(std::max(0, tot - rl));
            }
            if (impl->masterMeterDsp)
            {
                FMOD_DSP_METERING_INFO outInfo{};
                if (impl->masterMeterDsp->getMeteringInfo(nullptr, &outInfo) == FMOD_OK && outInfo.numchannels > 0)
                {
                    float maxRms = 0.0f, maxPk = 0.0f;
                    const int nc = std::min(static_cast<int>(outInfo.numchannels), 32);
                    for (int c = 0; c < nc; ++c)
                    {
                        if (outInfo.rmslevel[c] > maxRms) maxRms = outInfo.rmslevel[c];
                        if (outInfo.peaklevel[c] > maxPk) maxPk = outInfo.peaklevel[c];
                    }
                    d.outputRms = maxRms;
                    d.outputPeak = maxPk;
                    d.lastOutputPeak = maxPk;
                }
            }
        }
        if (impl->masterBus)
        {
            float vol = 0.0f, finalVol = 0.0f;
            if (impl->masterBus->getVolume(&vol, &finalVol) == FMOD_OK && std::isfinite(finalVol))
            {
                d.masterBusGain = finalVol;
            }
        }
        if (impl->vehiclesBus)
        {
            float vol = 0.0f, finalVol = 0.0f;
            if (impl->vehiclesBus->getVolume(&vol, &finalVol) == FMOD_OK && std::isfinite(finalVol))
            {
                d.vehicleBusGain = finalVol;
            }
        }
#endif
        return d;
    }

    void FmodAudioBackend::setMasterVolume(float volume) noexcept
    {
        impl->masterVolume = std::clamp(volume, 0.0f, 1.0f);
#ifdef HORIZON_ENABLE_FMOD
        impl->applyMasterGain();
#endif
    }

    float FmodAudioBackend::getMasterVolume() const noexcept { return impl->masterVolume; }

    void FmodAudioBackend::setMuted(bool muted) noexcept
    {
        impl->muted = muted;
#ifdef HORIZON_ENABLE_FMOD
        impl->applyMasterGain();
#endif
    }

    bool FmodAudioBackend::isMuted() const noexcept { return impl->muted; }

    void FmodAudioBackend::setListener(
        const Vec3& position,
        const Vec3& forward,
        const Vec3& up,
        const Vec3& velocity
    ) noexcept
    {
#ifdef HORIZON_ENABLE_FMOD
        if (!impl->studioSystem || !impl->initialized) return;
        FMOD_3D_ATTRIBUTES attr{};
        attr.position = toFmodVec(position);
        attr.velocity = sanitizeVelocity(velocity);
        orthonormalizeBasis(forward, up, attr.forward, attr.up);
        const FMOD_RESULT res = impl->studioSystem->setListenerAttributes(0, &attr);
        if (res != FMOD_OK) impl->recordError("setListenerAttributes", res);
#else
        (void)position; (void)forward; (void)up; (void)velocity;
#endif
    }

    bool FmodAudioBackend::loadBank(const std::string& bankPath, bool asyncLoad, std::string* outError)
    {
#ifdef HORIZON_ENABLE_FMOD
        if (!impl->studioSystem || !impl->initialized)
        {
            impl->errorMessage = "FMOD backend is not initialized.";
            if (outError) *outError = impl->errorMessage;
            return false;
        }
        if (impl->banks.find(bankPath) != impl->banks.end()) return true; // Prevent duplicate loads.

        FMOD::Studio::Bank* bank = nullptr;
        const FMOD_STUDIO_LOAD_BANK_FLAGS flags =
            asyncLoad ? FMOD_STUDIO_LOAD_BANK_NONBLOCKING : FMOD_STUDIO_LOAD_BANK_NORMAL;
        const FMOD_RESULT res = impl->studioSystem->loadBankFile(bankPath.c_str(), flags, &bank);
        if (res != FMOD_OK || !bank)
        {
            impl->recordError("loadBankFile", res);
            if (outError) *outError = impl->errorMessage;
            return false;
        }
        impl->banks[bankPath] = bank;
        // Refresh bus handles once banks are available.
        impl->refreshBuses();
        return true;
#else
        (void)bankPath; (void)asyncLoad;
        if (outError) *outError = impl->errorMessage;
        return false;
#endif
    }

    bool FmodAudioBackend::unloadBank(const std::string& bankPath)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->banks.find(bankPath);
        if (it == impl->banks.end()) return false;
        if (impl->studioSystem) impl->studioSystem->flushCommands();
        if (it->second) it->second->unload();
        impl->banks.erase(it);
        impl->bankSamplesRequested.erase(bankPath);
        impl->descriptions.clear();
        impl->masterBus = nullptr;
        impl->vehiclesBus = nullptr;
        return true;
#else
        (void)bankPath;
        return false;
#endif
    }

    void FmodAudioBackend::unloadAllBanks()
    {
#ifdef HORIZON_ENABLE_FMOD
        if (impl->studioSystem) impl->studioSystem->flushCommands();
        for (auto& [_, bank] : impl->banks) if (bank) bank->unload();
        impl->banks.clear();
        impl->bankSamplesRequested.clear();
        impl->descriptions.clear();
        impl->masterBus = nullptr;
        impl->vehiclesBus = nullptr;
#endif
    }

    bool FmodAudioBackend::isBankLoaded(const std::string& bankPath) const
    {
#ifdef HORIZON_ENABLE_FMOD
        const auto it = impl->banks.find(bankPath);
        if (it == impl->banks.end() || !it->second) return false;
        FMOD_STUDIO_LOADING_STATE st = FMOD_STUDIO_LOADING_STATE_UNLOADED;
        if (it->second->getLoadingState(&st) != FMOD_OK) return false;
        return st == FMOD_STUDIO_LOADING_STATE_LOADED;
#else
        (void)bankPath;
        return false;
#endif
    }

    bool FmodAudioBackend::loadClip(const std::string& /*clipName*/, const std::string& /*filepath*/, std::string* outError)
    {
        if (outError) *outError = "FMOD Studio backend uses .bank events instead of standalone clip loading.";
        return false;
    }

    AudioEventHandle FmodAudioBackend::createEventInstance(const std::string& eventPath, std::string* outError)
    {
#ifdef HORIZON_ENABLE_FMOD
        if (!impl->studioSystem || !impl->initialized)
        {
            impl->errorMessage = "FMOD backend is not initialized.";
            if (outError) *outError = impl->errorMessage;
            return kInvalidAudioEventHandle;
        }
        FMOD::Studio::EventDescription* desc = nullptr;
        auto dit = impl->descriptions.find(eventPath);
        if (dit != impl->descriptions.end())
        {
            desc = dit->second;
        }
        else
        {
            const FMOD_RESULT dres = impl->studioSystem->getEvent(eventPath.c_str(), &desc);
            if (dres != FMOD_OK || !desc)
            {
                ++impl->eventCreateFailures;
                impl->recordError("getEvent", dres);
                if (outError) *outError = impl->errorMessage;
                return kInvalidAudioEventHandle;
            }
            impl->descriptions[eventPath] = desc;
        }
        FMOD::Studio::EventInstance* inst = nullptr;
        const FMOD_RESULT ires = desc->createInstance(&inst);
        if (ires != FMOD_OK || !inst)
        {
            ++impl->eventCreateFailures;
            impl->recordError("createInstance", ires);
            if (outError) *outError = impl->errorMessage;
            return kInvalidAudioEventHandle;
        }
        const AudioEventHandle handle = impl->nextHandle++;
        impl->instances[handle] = inst;
        return handle;
#else
        (void)eventPath;
        if (outError) *outError = impl->errorMessage;
        return kInvalidAudioEventHandle;
#endif
    }

    bool FmodAudioBackend::startEvent(AudioEventHandle handle)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) { ++impl->eventStartFailures; return false; }
        const FMOD_RESULT res = it->second->start();
        if (res != FMOD_OK) { ++impl->eventStartFailures; impl->recordError("EventInstance::start", res); return false; }
        return true;
#else
        (void)handle;
        return false;
#endif
    }

    bool FmodAudioBackend::stopEvent(AudioEventHandle handle, bool allowFadeOut)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) { ++impl->eventStopFailures; return false; }
        const FMOD_RESULT res = it->second->stop(allowFadeOut ? FMOD_STUDIO_STOP_ALLOWFADEOUT : FMOD_STUDIO_STOP_IMMEDIATE);
        if (res != FMOD_OK) { ++impl->eventStopFailures; impl->recordError("EventInstance::stop", res); return false; }
        return true;
#else
        (void)handle; (void)allowFadeOut;
        return false;
#endif
    }

    bool FmodAudioBackend::releaseEvent(AudioEventHandle handle)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end()) return false;
        if (it->second)
        {
            it->second->stop(FMOD_STUDIO_STOP_IMMEDIATE);
            it->second->release();
        }
        impl->instances.erase(it);
        return true;
#else
        (void)handle;
        return false;
#endif
    }

    bool FmodAudioBackend::setEventParameter(AudioEventHandle handle, const std::string& paramName, float value)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        const FMOD_RESULT res = it->second->setParameterByName(paramName.c_str(), value);
        if (res != FMOD_OK) { impl->recordError("setParameterByName", res); return false; }
        return true;
#else
        (void)handle; (void)paramName; (void)value;
        return false;
#endif
    }

    bool FmodAudioBackend::setEvent3DAttributes(AudioEventHandle handle, const Vec3& position, const Vec3& velocity)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        FMOD_3D_ATTRIBUTES attr{};
        attr.position = toFmodVec(position);
        attr.velocity = sanitizeVelocity(velocity);
        orthonormalizeBasis(Vec3(0.0f, 0.0f, -1.0f), Vec3(0.0f, 1.0f, 0.0f), attr.forward, attr.up);
        const FMOD_RESULT res = it->second->set3DAttributes(&attr);
        if (res != FMOD_OK) { impl->recordError("set3DAttributes", res); return false; }
        return true;
#else
        (void)handle; (void)position; (void)velocity;
        return false;
#endif
    }

    bool FmodAudioBackend::setEventVolume(AudioEventHandle handle, float volume)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        const FMOD_RESULT res = it->second->setVolume(std::clamp(volume, 0.0f, 2.0f));
        return res == FMOD_OK;
#else
        (void)handle; (void)volume;
        return false;
#endif
    }

    bool FmodAudioBackend::setEventPitch(AudioEventHandle handle, float pitch)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        const FMOD_RESULT res = it->second->setPitch(std::clamp(pitch, 0.1f, 4.0f));
        return res == FMOD_OK;
#else
        (void)handle; (void)pitch;
        return false;
#endif
    }

    bool FmodAudioBackend::setEventPaused(AudioEventHandle handle, bool paused)
    {
#ifdef HORIZON_ENABLE_FMOD
        auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        const FMOD_RESULT res = it->second->setPaused(paused);
        return res == FMOD_OK;
#else
        (void)handle; (void)paused;
        return false;
#endif
    }

    bool FmodAudioBackend::isEventPlaying(AudioEventHandle handle) const noexcept
    {
#ifdef HORIZON_ENABLE_FMOD
        const auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return false;
        FMOD_STUDIO_PLAYBACK_STATE st = FMOD_STUDIO_PLAYBACK_STOPPED;
        if (it->second->getPlaybackState(&st) != FMOD_OK) return false;
        return st == FMOD_STUDIO_PLAYBACK_PLAYING || st == FMOD_STUDIO_PLAYBACK_STARTING;
#else
        (void)handle;
        return false;
#endif
    }

    AudioEventDiagnostic FmodAudioBackend::getEventDiagnostic(AudioEventHandle handle) const noexcept
    {
        AudioEventDiagnostic ed{};
#ifdef HORIZON_ENABLE_FMOD
        const auto it = impl->instances.find(handle);
        if (it == impl->instances.end() || !it->second) return ed;
        FMOD::Studio::EventInstance* inst = it->second;
        ed.valid = true;

        FMOD_STUDIO_PLAYBACK_STATE st = FMOD_STUDIO_PLAYBACK_STOPPED;
        if (inst->getPlaybackState(&st) == FMOD_OK)
        {
            ed.playbackStateKnown = true;
            ed.playbackState = static_cast<std::uint32_t>(st);
            ed.playing = (st == FMOD_STUDIO_PLAYBACK_PLAYING || st == FMOD_STUDIO_PLAYBACK_STARTING);
        }

        float vol = 0.0f, finalVol = 0.0f;
        if (inst->getVolume(&vol, &finalVol) == FMOD_OK && std::isfinite(finalVol))
        {
            ed.volume = finalVol;
        }

        FMOD::ChannelGroup* cg = nullptr;
        if (inst->getChannelGroup(&cg) == FMOD_OK && cg)
        {
            int realCount = 0, virtCount = 0;
            float maxAud = 0.0f, maxRms = 0.0f, maxPeak = 0.0f;
            bool sawChannel = false, rmsKnown = false;
            collectChannelGroupStats(cg, 0, realCount, virtCount, maxAud, sawChannel, rmsKnown, maxRms, maxPeak);
            if (sawChannel)
            {
                ed.realKnown = true;
                ed.realVoiceCount = realCount;
                ed.virtualVoiceCount = virtCount;
                ed.gainKnown = true;
                ed.audibility = maxAud;
            }
            if (rmsKnown)
            {
                ed.rmsKnown = true;
                ed.rms = maxRms;
                ed.peak = maxPeak;
            }
        }
#else
        (void)handle;
#endif
        return ed;
    }

    AudioEventHandle FmodAudioBackend::playClipOrEvent(
        const std::string& name,
        float volume,
        float pitch,
        bool loop,
        bool spatial,
        const Vec3& position,
        std::string* outError
    )
    {
#ifdef HORIZON_ENABLE_FMOD
        const AudioEventHandle h = createEventInstance(name, outError);
        if (h == kInvalidAudioEventHandle) return kInvalidAudioEventHandle;
        setEventVolume(h, volume);
        setEventPitch(h, pitch);
        if (spatial) setEvent3DAttributes(h, position);
        startEvent(h);
        if (!loop)
        {
            // Fire-and-forget: hand ownership to FMOD to clean up once stopped.
            auto it = impl->instances.find(h);
            if (it != impl->instances.end() && it->second)
            {
                it->second->release();
                impl->instances.erase(it);
            }
            return kInvalidAudioEventHandle;
        }
        return h;
#else
        (void)name; (void)volume; (void)pitch; (void)loop; (void)spatial; (void)position;
        if (outError) *outError = impl->errorMessage;
        return kInvalidAudioEventHandle;
#endif
    }

    void FmodAudioBackend::update(float /*deltaTime*/) noexcept
    {
        const auto t0 = std::chrono::steady_clock::now();
        if (impl->hasLastUpdateTime)
        {
            impl->lastUpdateIntervalMs = std::chrono::duration<float, std::milli>(t0 - impl->lastUpdateTime).count();
        }
        impl->lastUpdateTime = t0;
        impl->hasLastUpdateTime = true;
#ifdef HORIZON_ENABLE_FMOD
        if (impl->studioSystem && impl->initialized)
        {
            // Ensure async-loaded banks keep their Vorbis sample data hot (prevents silent/late playback).
            for (auto& [path, bank] : impl->banks)
            {
                if (!bank || impl->bankSamplesRequested[path]) continue;
                FMOD_STUDIO_LOADING_STATE st = FMOD_STUDIO_LOADING_STATE_UNLOADED;
                if (bank->getLoadingState(&st) == FMOD_OK && st == FMOD_STUDIO_LOADING_STATE_LOADED)
                {
                    bank->loadSampleData();
                    impl->bankSamplesRequested[path] = true;
                    // Async banks weren't loaded when loadBank() returned, so refresh bus handles now.
                    impl->refreshBuses();
                }
            }
            const FMOD_RESULT res = impl->studioSystem->update();
            if (res != FMOD_OK) impl->recordError("Studio::System::update", res);
        }
#endif
        const auto t1 = std::chrono::steady_clock::now();
        impl->lastUpdateCpuUs = std::chrono::duration<float, std::micro>(t1 - t0).count();
    }
}
