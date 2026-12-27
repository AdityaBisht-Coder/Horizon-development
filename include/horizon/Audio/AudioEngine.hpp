#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    enum class AudioChannel
    {
        SFX = 0,
        Music = 1,
        UI = 2
    };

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
    };

    class AudioEngine
    {
    public:
        AudioEngine() = default;
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        // If headless=true, clips load and trigger cleanly without OS sound output.
        bool initialize(bool headlessMode = false);
        void shutdown();

        bool isInitialized() const noexcept;
        bool isHeadless() const noexcept;

        void setMasterVolume(float volume) noexcept;
        float getMasterVolume() const noexcept;

        void setChannelVolume(AudioChannel channel, float volume) noexcept;
        float getChannelVolume(AudioChannel channel) const noexcept;
        void setChannelMuted(AudioChannel channel, bool isMuted) noexcept;
        bool isChannelMuted(AudioChannel channel) const noexcept;

        void setMuted(bool isMuted) noexcept;
        bool isMuted() const noexcept;

        void registerBuiltInSounds();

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

        bool registerTone(
            const std::string& clipName,
            float frequencyHz,
            float durationSeconds,
            float endFrequencyHz = -1.0f,
            float gain = 0.45f
        );

        bool playClip(
            const std::string& clipName,
            float volume = 1.0f,
            AudioChannel channel = AudioChannel::SFX
        );

        void stopAll();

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
        std::unordered_map<std::string, AudioClip> clips;
        float masterVolume = 0.7f;
        float channelVolumes[3] = { 1.0f, 0.8f, 0.9f };
        bool channelMuted[3] = { false, false, false };
        bool muted = false;
        bool initialized = false;
        bool headless = false;
        std::size_t totalPlayCount = 0;
        std::string lastPlayedClip;
    };
}
