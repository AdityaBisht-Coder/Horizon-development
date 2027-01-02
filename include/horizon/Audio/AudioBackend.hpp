/**
 * @file AudioBackend.hpp
 * @brief Abstract IAudioBackend contract, configuration, capabilities, and voice diagnostics.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration AudioBackendType declared in AudioBackend.hpp.
    enum class AudioBackendType : std::uint8_t
    {
        BuiltIn = 0,
        FMOD = 1
    };

    inline constexpr const char* audioBackendTypeToString(AudioBackendType type) noexcept
    {
        switch (type)
        {
        case AudioBackendType::BuiltIn: return "BuiltIn";
        case AudioBackendType::FMOD:    return "FMOD";
        default:                        return "Unknown";
        }
    }

    bool parseAudioBackendType(const std::string& text, AudioBackendType& outType) noexcept;

    using AudioEventHandle = std::uint64_t;
    inline constexpr AudioEventHandle kInvalidAudioEventHandle = 0;

    /// @brief Public struct AudioBackendConfig declared in AudioBackend.hpp.
    struct AudioBackendConfig
    {
        AudioBackendType type = AudioBackendType::BuiltIn;
        bool headless = false;
        float masterVolume = 0.70f;
        int maxChannels = 64;
        std::string bankDirectory;
        bool asynchronousBankLoading = true;
        bool enableLiveUpdate = false;
        // Explicit policy: NEVER silently swap FMOD -> BuiltIn unless caller opts in.
        bool allowFallbackToBuiltIn = false;
    };

    /// @brief Public struct AudioBackendCapabilities declared in AudioBackend.hpp.
    struct AudioBackendCapabilities
    {
        bool compiledIn = false;
        bool supportsEvents = false;
        bool supportsBanks = false;
        bool supportsParameters = false;
        bool supports3D = false;
        bool supportsAsyncBankLoad = false;
        bool supportsLiveUpdate = false;
        bool supportsHeadless = false;
    };

    /// @brief Public struct AudioBackendDiagnostics declared in AudioBackend.hpp.
    struct AudioBackendDiagnostics
    {
        AudioBackendType backendType = AudioBackendType::BuiltIn;
        std::string backendName;
        std::string backendVersion;
        std::string outputDeviceName;
        bool initialized = false;
        bool deviceOpen = false;
        bool threadRunning = false;
        bool headless = false;
        bool muted = false;
        float masterVolume = 0.0f;
        std::size_t loadedBanks = 0;
        std::size_t activeEvents = 0;
        std::size_t activeVoices = 0;
        std::size_t playingVoices = 0;
        std::uint64_t buffersSubmitted = 0;
        std::uint64_t framesMixed = 0;
        std::uint32_t eventCreateFailures = 0;
        std::uint32_t eventStartFailures = 0;
        std::uint32_t eventStopFailures = 0;
        float lastOutputPeak = 0.0f;
        float updateCpuUs = 0.0f;
        std::uint32_t errorCode = 0;
        std::string errorMessage;
        std::vector<std::string> loadedBankNames;

        // Phase 4.2.4 deep signal-chain diagnostics (negative float values = UNKNOWN).
        bool fmodReady = false;
        bool coreReady = false;
        bool outputReady = false;
        std::size_t realVoices = 0;
        std::size_t virtualVoices = 0;
        float masterBusGain = -1.0f;
        float vehicleBusGain = -1.0f;
        float outputRms = -1.0f;
        float outputPeak = -1.0f;
        float updateIntervalMs = 0.0f;
    };

    // Per-event signal-chain snapshot distinguishing PLAY vs REAL vs GAIN (zero allocations).
    /// @brief Public struct AudioEventDiagnostic declared in AudioBackend.hpp.
    struct AudioEventDiagnostic
    {
        bool valid = false;
        bool playbackStateKnown = false;
        bool playing = false;
        std::uint32_t playbackState = 0; // FMOD_STUDIO_PLAYBACK_STATE value (0=PLAYING,2=STOPPED,...)
        bool realKnown = false;
        int realVoiceCount = 0;
        int virtualVoiceCount = 0;
        bool gainKnown = false;
        float audibility = 0.0f;
        float volume = 0.0f;
        bool rmsKnown = false;
        float rms = 0.0f;
        float peak = 0.0f;
    };

    // Backend-independent audio abstraction. Contains zero FMOD types or headers.
    // All methods are intended to be called from the main/game thread.
    /// @brief Public class IAudioBackend declared in AudioBackend.hpp.
    class IAudioBackend
    {
    public:
        virtual ~IAudioBackend() = default;

        virtual bool initialize(const AudioBackendConfig& config, std::string* outError = nullptr) = 0;
        virtual void shutdown() = 0;

        [[nodiscard]] virtual bool isInitialized() const noexcept = 0;
        [[nodiscard]] virtual AudioBackendType getType() const noexcept = 0;
        [[nodiscard]] virtual AudioBackendCapabilities getCapabilities() const noexcept = 0;
        [[nodiscard]] virtual AudioBackendDiagnostics getDiagnostics() const = 0;

        virtual void setMasterVolume(float volume) noexcept = 0;
        [[nodiscard]] virtual float getMasterVolume() const noexcept = 0;
        virtual void setMuted(bool muted) noexcept = 0;
        [[nodiscard]] virtual bool isMuted() const noexcept = 0;

        virtual void setListener(
            const Vec3& position,
            const Vec3& forward,
            const Vec3& up,
            const Vec3& velocity = Vec3(0.0f, 0.0f, 0.0f)
        ) noexcept = 0;

        // Bank management (event-driven backends like FMOD; BuiltIn returns unsupported error).
        virtual bool loadBank(const std::string& bankPath, bool asyncLoad, std::string* outError = nullptr) = 0;
        virtual bool unloadBank(const std::string& bankPath) = 0;
        virtual void unloadAllBanks() = 0;
        [[nodiscard]] virtual bool isBankLoaded(const std::string& bankPath) const = 0;

        // Sample/clip loading (BuiltIn backend).
        virtual bool loadClip(const std::string& clipName, const std::string& filepath, std::string* outError = nullptr) = 0;

        // Unified event / clip lifecycle (Horizon-owned handles only).
        virtual AudioEventHandle createEventInstance(const std::string& eventPath, std::string* outError = nullptr) = 0;
        virtual bool startEvent(AudioEventHandle handle) = 0;
        virtual bool stopEvent(AudioEventHandle handle, bool allowFadeOut = true) = 0;
        virtual bool releaseEvent(AudioEventHandle handle) = 0;
        virtual bool setEventParameter(AudioEventHandle handle, const std::string& paramName, float value) = 0;
        virtual bool setEvent3DAttributes(
            AudioEventHandle handle,
            const Vec3& position,
            const Vec3& velocity = Vec3(0.0f, 0.0f, 0.0f)
        ) = 0;
        virtual bool setEventVolume(AudioEventHandle handle, float volume) = 0;
        virtual bool setEventPitch(AudioEventHandle handle, float pitch) = 0;
        virtual bool setEventPaused(AudioEventHandle handle, bool paused) = 0;
        [[nodiscard]] virtual bool isEventPlaying(AudioEventHandle handle) const noexcept = 0;
        [[nodiscard]] virtual AudioEventDiagnostic getEventDiagnostic(AudioEventHandle /*handle*/) const noexcept { return AudioEventDiagnostic{}; }

        // Convenience one-shot / looping playback usable on both BuiltIn and FMOD backends.
        virtual AudioEventHandle playClipOrEvent(
            const std::string& name,
            float volume = 1.0f,
            float pitch = 1.0f,
            bool loop = false,
            bool spatial = false,
            const Vec3& position = Vec3(0.0f, 0.0f, 0.0f),
            std::string* outError = nullptr
        ) = 0;

        virtual void update(float deltaTime) noexcept = 0;
    };

    /// @brief Public class AudioBackendFactory declared in AudioBackend.hpp.
    class AudioBackendFactory
    {
    public:
        [[nodiscard]] static bool isBackendAvailable(AudioBackendType type) noexcept;
        [[nodiscard]] static std::unique_ptr<IAudioBackend> create(
            AudioBackendType type,
            std::string* outError = nullptr
        );
        // Applies explicit fallback policy: if type==FMOD and unavailable, fails unless allowFallbackToBuiltIn==true.
        [[nodiscard]] static std::unique_ptr<IAudioBackend> createWithPolicy(
            const AudioBackendConfig& config,
            std::string* outError = nullptr
        );
    };
}
