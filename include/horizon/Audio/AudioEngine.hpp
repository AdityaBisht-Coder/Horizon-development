/**
 * @file AudioEngine.hpp
 * @brief Built-in 32-voice stereo 44.1 kHz WinMM software mixer with 3D panning and Media Foundation decoding.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration AudioChannel declared in AudioEngine.hpp.
    enum class AudioChannel
    {
        SFX = 0,
        Music = 1,
        UI = 2
    };

    using VoiceHandle = std::uint64_t;
    inline constexpr VoiceHandle kInvalidVoiceHandle = 0;

    /// @brief Public struct AudioClip declared in AudioEngine.hpp.
    struct AudioClip
    {
        std::string name;
        std::uint32_t sampleRate = 22050;
        std::uint16_t channels = 1;
        std::vector<std::int16_t> samples;
        std::vector<std::uint8_t> wavBytes;

        double durationSeconds() const noexcept
        {
            if (sampleRate == 0 || channels == 0)
            {
                return 0.0;
            }
            return static_cast<double>(samples.size()) /
                   static_cast<double>(sampleRate * channels);
        }

        std::size_t memoryBytes() const noexcept
        {
            return samples.size() * sizeof(std::int16_t) + wavBytes.size();
        }
    };

    /// @brief Public struct AudioListener declared in AudioEngine.hpp.
    struct AudioListener
    {
        Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
        Vec3 forward = Vec3(0.0f, 0.0f, -1.0f);
        Vec3 up = Vec3(0.0f, 1.0f, 0.0f);
    };

    /// @brief Public class AudioEngine declared in AudioEngine.hpp.
    class AudioEngine
    {
    public:
        static constexpr std::uint32_t kMixerSampleRate = 44100;
        static constexpr std::size_t kMaxVoices = 32;

        AudioEngine() = default;
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        // If headless=true, clips load, mix, and track voices cleanly without OS sound output.
        bool initialize(bool headlessMode = false);
        void shutdown();

        bool isInitialized() const noexcept;
        bool isHeadless() const noexcept;

        // Live backend diagnostics (safe to call from main/UI/test threads).
        const char* getBackendName() const noexcept;
        bool isDeviceOpen() const noexcept;
        bool isThreadRunning() const noexcept;
        std::uint32_t getLastErrorCode() const noexcept;
        std::string getLastErrorMessage() const;
        std::string getOutputDeviceName() const;
        std::uint64_t getBuffersSubmittedCount() const noexcept;
        std::uint64_t getFramesMixedCount() const noexcept;
        float getLastOutputPeak() const noexcept;

        void setMasterVolume(float volume) noexcept;
        float getMasterVolume() const noexcept;

        void setChannelVolume(AudioChannel channel, float volume) noexcept;
        float getChannelVolume(AudioChannel channel) const noexcept;
        void setChannelMuted(AudioChannel channel, bool isMuted) noexcept;
        bool isChannelMuted(AudioChannel channel) const noexcept;

        void setMuted(bool isMuted) noexcept;
        bool isMuted() const noexcept;

        void registerBuiltInSounds();

        // Unified loader: dispatches .wav (built-in PCM parser) and .mp3/.m4a/.aac/.flac
        // (Windows Media Foundation on Win32; explicit error elsewhere).
        bool loadAudioFile(
            const std::string& clipName,
            const std::string& filepath,
            std::string* errorMessage = nullptr
        );

        bool loadWavFile(
            const std::string& clipName,
            const std::string& filepath,
            std::string* errorMessage = nullptr
        );

        bool loadWavMemory(
            const std::string& clipName,
            const std::vector<std::uint8_t>& bytes,
            std::string* errorMessage = nullptr
        );

        bool unloadClip(const std::string& clipName);
        void clearClips();
        std::size_t getTotalClipMemoryBytes() const noexcept;

        bool registerTone(
            const std::string& clipName,
            float frequencyHz,
            float durationSeconds,
            float endFrequencyHz = -1.0f,
            float gain = 0.45f
        );

        // Simple fire-and-forget playback (backward compatible with v0.37.1).
        bool playClip(
            const std::string& clipName,
            float volume = 1.0f,
            AudioChannel channel = AudioChannel::SFX
        );

        // Multi-voice playback with looping and pitch control.
        VoiceHandle playClipEx(
            const std::string& clipName,
            float volume = 1.0f,
            AudioChannel channel = AudioChannel::SFX,
            float pitch = 1.0f,
            bool loop = false
        );

        // 3D positional playback with distance attenuation & stereo panning.
        VoiceHandle playClip3D(
            const std::string& clipName,
            const Vec3& sourcePosition,
            float volume = 1.0f,
            AudioChannel channel = AudioChannel::SFX,
            float pitch = 1.0f,
            bool loop = false,
            float minDistance = 2.0f,
            float maxDistance = 50.0f
        );

        void setListener(const Vec3& position, const Vec3& forward, const Vec3& up) noexcept;
        AudioListener getListener() const noexcept;

        bool setVoiceVolume(VoiceHandle handle, float volume) noexcept;
        bool setVoicePitch(VoiceHandle handle, float pitch) noexcept;
        bool setVoiceLooping(VoiceHandle handle, bool loop) noexcept;
        bool setVoicePosition(VoiceHandle handle, const Vec3& pos) noexcept;
        bool pauseVoice(VoiceHandle handle) noexcept;
        bool resumeVoice(VoiceHandle handle) noexcept;
        bool stopVoice(VoiceHandle handle) noexcept;
        bool isVoicePlaying(VoiceHandle handle) const noexcept;
        std::size_t getActiveVoiceCount() const noexcept;
        std::size_t getPlayingVoiceCount() const noexcept;

        void stopAll();

        // Mixes frameCount stereo interleaved float samples [-1, 1] and advances all active voices.
        // Used internally by the WaveOut thread and callable directly in headless deterministic tests.
        void mixStereoFrames(float* outInterleavedStereo, std::size_t frameCount) noexcept;

        bool hasClip(const std::string& clipName) const;
        const AudioClip* getClip(const std::string& clipName) const;
        std::vector<std::string> getClipNames() const;
        std::size_t getTotalPlayCount() const noexcept;
        const std::string& getLastPlayedClip() const noexcept;

        static std::vector<std::uint8_t> buildWavBytes(
            const std::vector<std::int16_t>& samples,
            std::uint32_t sampleRate,
            std::uint16_t channels
        );

    private:
        struct ActiveVoice
        {
            VoiceHandle handle = kInvalidVoiceHandle;
            const AudioClip* clip = nullptr;
            double framePosition = 0.0;
            float volume = 1.0f;
            float pitch = 1.0f;
            AudioChannel channel = AudioChannel::SFX;
            bool loop = false;
            bool paused = false;
            bool active = false;

            bool spatial = false;
            Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
            float minDistance = 2.0f;
            float maxDistance = 50.0f;
        };

        void startMixerThread();
        void stopMixerThread();
        void mixerThreadMain();
        ActiveVoice* findVoiceLocked(VoiceHandle handle) noexcept;
        const ActiveVoice* findVoiceLocked(VoiceHandle handle) const noexcept;
        void computeStereoGainsLocked(const ActiveVoice& v, float& outLeft, float& outRight) const noexcept;

        mutable std::mutex mutex;
        std::unordered_map<std::string, AudioClip> clips;
        std::vector<ActiveVoice> voices;
        VoiceHandle nextVoiceHandle = 1;

        AudioListener listener;
        float masterVolume = 0.7f;
        float channelVolumes[3] = { 1.0f, 0.8f, 0.9f };
        bool channelMuted[3] = { false, false, false };
        bool muted = false;
        bool initialized = false;
        bool headless = false;
        std::size_t totalPlayCount = 0;
        std::string lastPlayedClip;

        std::atomic<bool> stopThread{ false };
        std::atomic<bool> threadRunning{ false };
        std::atomic<bool> deviceOpen{ false };
        std::atomic<bool> startupComplete{ false };
        std::atomic<std::uint32_t> lastErrorCode{ 0 };
        std::atomic<std::uint64_t> buffersSubmitted{ 0 };
        std::atomic<std::uint64_t> framesMixed{ 0 };
        std::atomic<float> lastOutputPeak{ 0.0f };
        std::string lastErrorMessage;
        std::string outputDeviceName;
        mutable std::mutex statusMutex;
        std::condition_variable startupCv;
        std::thread mixerThread;
    };
}
