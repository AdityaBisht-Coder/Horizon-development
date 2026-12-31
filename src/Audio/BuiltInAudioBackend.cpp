#include "horizon/Audio/BuiltInAudioBackend.hpp"

#include "horizon/Core/Version.hpp"

#include <algorithm>
#include <chrono>

namespace horizon
{
    BuiltInAudioBackend::BuiltInAudioBackend()
        : ownedEngine(std::make_unique<AudioEngine>())
        , engine(ownedEngine.get())
        , ownsEngine(true)
    {
    }

    BuiltInAudioBackend::BuiltInAudioBackend(AudioEngine& externalEngine)
        : engine(&externalEngine)
        , ownsEngine(false)
    {
    }

    BuiltInAudioBackend::~BuiltInAudioBackend()
    {
        if (ownsEngine)
        {
            shutdown();
        }
        else
        {
            events.clear();
            initialized = false;
        }
    }

    bool BuiltInAudioBackend::initialize(const AudioBackendConfig& config, std::string* outError)
    {
        lastError.clear();
        if (!engine)
        {
            lastError = "BuiltInAudioBackend has no valid AudioEngine instance.";
            if (outError) *outError = lastError;
            return false;
        }
        if (!engine->initialize(config.headless))
        {
            lastError = "AudioEngine::initialize() failed.";
            if (outError) *outError = lastError;
            return false;
        }
        engine->setMasterVolume(std::clamp(config.masterVolume, 0.0f, 1.0f));
        initialized = true;
        if (!config.headless && (!engine->isDeviceOpen() || engine->getLastErrorCode() != 0))
        {
            lastError = engine->getLastErrorMessage();
            if (outError) *outError = lastError;
        }
        return true;
    }

    void BuiltInAudioBackend::shutdown()
    {
        events.clear();
        if (engine && ownsEngine)
        {
            engine->shutdown();
        }
        initialized = false;
    }

    bool BuiltInAudioBackend::isInitialized() const noexcept
    {
        return initialized && engine != nullptr && engine->isInitialized();
    }

    AudioBackendType BuiltInAudioBackend::getType() const noexcept
    {
        return AudioBackendType::BuiltIn;
    }

    AudioBackendCapabilities BuiltInAudioBackend::getCapabilities() const noexcept
    {
        AudioBackendCapabilities caps{};
        caps.compiledIn = true;
        caps.supportsEvents = false;
        caps.supportsBanks = false;
        caps.supportsParameters = false;
        caps.supports3D = true;
        caps.supportsAsyncBankLoad = false;
        caps.supportsLiveUpdate = false;
        caps.supportsHeadless = true;
        return caps;
    }

    AudioBackendDiagnostics BuiltInAudioBackend::getDiagnostics() const
    {
        AudioBackendDiagnostics d{};
        d.backendType = AudioBackendType::BuiltIn;
        d.backendName = engine ? engine->getBackendName() : "BuiltIn (Null)";
        d.backendVersion = std::string("Horizon AudioEngine ") + kVersionString;
        d.initialized = isInitialized();
        d.coreReady = isInitialized();
        d.fmodReady = false;
        d.updateCpuUs = lastUpdateCpuUs;
        d.activeEvents = events.size();
        if (engine)
        {
            d.outputDeviceName = engine->getOutputDeviceName();
            d.deviceOpen = engine->isDeviceOpen();
            d.outputReady = engine->isDeviceOpen() && !engine->isHeadless();
            d.threadRunning = engine->isThreadRunning();
            d.headless = engine->isHeadless();
            d.muted = engine->isMuted();
            d.masterVolume = engine->getMasterVolume();
            d.activeVoices = engine->getActiveVoiceCount();
            d.playingVoices = engine->getPlayingVoiceCount();
            d.realVoices = d.playingVoices;
            d.virtualVoices = (d.activeVoices > d.playingVoices) ? (d.activeVoices - d.playingVoices) : 0;
            d.buffersSubmitted = engine->getBuffersSubmittedCount();
            d.framesMixed = engine->getFramesMixedCount();
            d.lastOutputPeak = engine->getLastOutputPeak();
            d.outputPeak = d.lastOutputPeak;
            d.errorCode = engine->getLastErrorCode();
            d.errorMessage = engine->getLastErrorMessage().empty() ? lastError : engine->getLastErrorMessage();
        }
        else
        {
            d.errorMessage = lastError;
        }
        return d;
    }

    void BuiltInAudioBackend::setMasterVolume(float volume) noexcept
    {
        if (engine) engine->setMasterVolume(std::clamp(volume, 0.0f, 1.0f));
    }

    float BuiltInAudioBackend::getMasterVolume() const noexcept
    {
        return engine ? engine->getMasterVolume() : 0.0f;
    }

    void BuiltInAudioBackend::setMuted(bool muted) noexcept
    {
        if (engine) engine->setMuted(muted);
    }

    bool BuiltInAudioBackend::isMuted() const noexcept
    {
        return engine ? engine->isMuted() : false;
    }

    void BuiltInAudioBackend::setListener(
        const Vec3& position,
        const Vec3& forward,
        const Vec3& up,
        const Vec3& /*velocity*/
    ) noexcept
    {
        if (engine) engine->setListener(position, forward, up);
    }

    bool BuiltInAudioBackend::loadBank(const std::string& /*bankPath*/, bool /*asyncLoad*/, std::string* outError)
    {
        lastError = "BuiltIn audio backend does not support FMOD .bank files.";
        if (outError) *outError = lastError;
        return false;
    }

    bool BuiltInAudioBackend::unloadBank(const std::string& /*bankPath*/) { return false; }
    void BuiltInAudioBackend::unloadAllBanks() {}
    bool BuiltInAudioBackend::isBankLoaded(const std::string& /*bankPath*/) const { return false; }

    bool BuiltInAudioBackend::loadClip(const std::string& clipName, const std::string& filepath, std::string* outError)
    {
        if (!engine)
        {
            if (outError) *outError = "BuiltIn audio backend not initialized.";
            return false;
        }
        return engine->loadAudioFile(clipName, filepath, outError);
    }

    AudioEventHandle BuiltInAudioBackend::createEventInstance(const std::string& eventPath, std::string* outError)
    {
        if (!isInitialized())
        {
            lastError = "BuiltIn audio backend is not initialized.";
            if (outError) *outError = lastError;
            return kInvalidAudioEventHandle;
        }
        if (!engine->hasClip(eventPath))
        {
            lastError = "Clip not found in BuiltIn AudioEngine: " + eventPath;
            if (outError) *outError = lastError;
            return kInvalidAudioEventHandle;
        }
        const AudioEventHandle h = nextHandle++;
        events[h] = EventEntry{ eventPath, kInvalidVoiceHandle, 1.0f, 1.0f, false, false, Vec3{} };
        return h;
    }

    bool BuiltInAudioBackend::startEvent(AudioEventHandle handle)
    {
        if (!isInitialized()) return false;
        auto it = events.find(handle);
        if (it == events.end()) return false;
        EventEntry& e = it->second;
        if (e.voice != kInvalidVoiceHandle) engine->stopVoice(e.voice);
        e.voice = e.spatial
            ? engine->playClip3D(e.clipName, e.position, e.volume, AudioChannel::SFX, e.pitch, true)
            : engine->playClipEx(e.clipName, e.volume, AudioChannel::SFX, e.pitch, true);
        if (e.voice == kInvalidVoiceHandle) return false;
        if (e.paused) engine->pauseVoice(e.voice);
        return true;
    }

    bool BuiltInAudioBackend::stopEvent(AudioEventHandle handle, bool /*allowFadeOut*/)
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            engine->stopVoice(it->second.voice);
            it->second.voice = kInvalidVoiceHandle;
        }
        return true;
    }

    bool BuiltInAudioBackend::releaseEvent(AudioEventHandle handle)
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            engine->stopVoice(it->second.voice);
        }
        events.erase(it);
        return true;
    }

    bool BuiltInAudioBackend::setEventParameter(AudioEventHandle /*handle*/, const std::string& /*paramName*/, float /*value*/)
    {
        // BuiltIn AudioEngine uses direct clip volume/pitch rather than named FMOD Studio parameters.
        return false;
    }

    bool BuiltInAudioBackend::setEvent3DAttributes(
        AudioEventHandle handle,
        const Vec3& position,
        const Vec3& /*velocity*/
    )
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        it->second.spatial = true;
        it->second.position = position;
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            engine->setVoicePosition(it->second.voice, position);
        }
        return true;
    }

    bool BuiltInAudioBackend::setEventVolume(AudioEventHandle handle, float volume)
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        it->second.volume = std::clamp(volume, 0.0f, 1.0f);
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            engine->setVoiceVolume(it->second.voice, it->second.volume);
        }
        return true;
    }

    bool BuiltInAudioBackend::setEventPitch(AudioEventHandle handle, float pitch)
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        it->second.pitch = std::clamp(pitch, 0.1f, 4.0f);
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            engine->setVoicePitch(it->second.voice, it->second.pitch);
        }
        return true;
    }

    bool BuiltInAudioBackend::setEventPaused(AudioEventHandle handle, bool paused)
    {
        auto it = events.find(handle);
        if (it == events.end()) return false;
        it->second.paused = paused;
        if (engine && it->second.voice != kInvalidVoiceHandle)
        {
            return paused ? engine->pauseVoice(it->second.voice) : engine->resumeVoice(it->second.voice);
        }
        return true;
    }

    bool BuiltInAudioBackend::isEventPlaying(AudioEventHandle handle) const noexcept
    {
        if (!engine) return false;
        const auto it = events.find(handle);
        if (it == events.end() || it->second.voice == kInvalidVoiceHandle) return false;
        return engine->isVoicePlaying(it->second.voice);
    }

    AudioEventHandle BuiltInAudioBackend::playClipOrEvent(
        const std::string& name,
        float volume,
        float pitch,
        bool loop,
        bool spatial,
        const Vec3& position,
        std::string* outError
    )
    {
        if (!isInitialized())
        {
            if (outError) *outError = "BuiltIn audio backend is not initialized.";
            return kInvalidAudioEventHandle;
        }
        const VoiceHandle vh = spatial
            ? engine->playClip3D(name, position, volume, AudioChannel::SFX, pitch, loop)
            : engine->playClipEx(name, volume, AudioChannel::SFX, pitch, loop);
        if (vh == kInvalidVoiceHandle)
        {
            lastError = "Clip not found or voice unavailable: " + name;
            if (outError) *outError = lastError;
            return kInvalidAudioEventHandle;
        }
        if (!loop) return kInvalidAudioEventHandle; // Fire-and-forget one-shot
        const AudioEventHandle h = nextHandle++;
        events[h] = EventEntry{ name, vh, std::clamp(volume, 0.0f, 1.0f), std::clamp(pitch, 0.1f, 4.0f), false, spatial, position };
        return h;
    }

    void BuiltInAudioBackend::update(float /*deltaTime*/) noexcept
    {
        const auto t0 = std::chrono::steady_clock::now();
        // Clean up finished tracked entries without allocating.
        for (auto it = events.begin(); it != events.end(); )
        {
            if (it->second.voice != kInvalidVoiceHandle && engine && !engine->isVoicePlaying(it->second.voice) && !it->second.paused)
            {
                it->second.voice = kInvalidVoiceHandle;
            }
            ++it;
        }
        const auto t1 = std::chrono::steady_clock::now();
        lastUpdateCpuUs = std::chrono::duration<float, std::micro>(t1 - t0).count();
    }
}
