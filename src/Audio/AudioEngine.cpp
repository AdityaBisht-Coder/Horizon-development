#include "horizon/Audio/AudioEngine.hpp"

#include "horizon/Core/Math.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#endif

namespace horizon
{
    namespace
    {
        std::uint16_t readU16(const std::uint8_t* ptr) noexcept
        {
            return static_cast<std::uint16_t>(ptr[0]) |
                   static_cast<std::uint16_t>(static_cast<std::uint16_t>(ptr[1]) << 8);
        }

        std::uint32_t readU32(const std::uint8_t* ptr) noexcept
        {
            return static_cast<std::uint32_t>(ptr[0]) |
                   (static_cast<std::uint32_t>(ptr[1]) << 8) |
                   (static_cast<std::uint32_t>(ptr[2]) << 16) |
                   (static_cast<std::uint32_t>(ptr[3]) << 24);
        }

        void appendU16(std::vector<std::uint8_t>& out, std::uint16_t value)
        {
            out.push_back(static_cast<std::uint8_t>(value & 0xFF));
            out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
        }

        void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value)
        {
            out.push_back(static_cast<std::uint8_t>(value & 0xFF));
            out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
            out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
            out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
        }

        void appendTag(std::vector<std::uint8_t>& out, const char tag[4])
        {
            for (int i = 0; i < 4; ++i)
            {
                out.push_back(static_cast<std::uint8_t>(tag[i]));
            }
        }
    }

    AudioEngine::~AudioEngine()
    {
        shutdown();
    }

    bool AudioEngine::initialize(bool headlessMode)
    {
        headless = headlessMode;
        initialized = true;
        registerBuiltInSounds();
        return true;
    }

    void AudioEngine::shutdown()
    {
        if (!initialized)
        {
            return;
        }
        stopAll();
        clips.clear();
        initialized = false;
    }

    bool AudioEngine::isInitialized() const noexcept
    {
        return initialized;
    }

    bool AudioEngine::isHeadless() const noexcept
    {
        return headless;
    }

    void AudioEngine::setMasterVolume(float volume) noexcept
    {
        masterVolume = std::clamp(volume, 0.0f, 1.0f);
    }

    float AudioEngine::getMasterVolume() const noexcept
    {
        return masterVolume;
    }

    void AudioEngine::setChannelVolume(AudioChannel channel, float volume) noexcept
    {
        const int idx = static_cast<int>(channel);
        if (idx >= 0 && idx < 3) channelVolumes[idx] = std::clamp(volume, 0.0f, 1.0f);
    }

    float AudioEngine::getChannelVolume(AudioChannel channel) const noexcept
    {
        const int idx = static_cast<int>(channel);
        return (idx >= 0 && idx < 3) ? channelVolumes[idx] : 1.0f;
    }

    void AudioEngine::setChannelMuted(AudioChannel channel, bool isMuted) noexcept
    {
        const int idx = static_cast<int>(channel);
        if (idx >= 0 && idx < 3) channelMuted[idx] = isMuted;
    }

    bool AudioEngine::isChannelMuted(AudioChannel channel) const noexcept
    {
        const int idx = static_cast<int>(channel);
        return (idx >= 0 && idx < 3) ? channelMuted[idx] : false;
    }

    void AudioEngine::setMuted(bool isMuted) noexcept
    {
        muted = isMuted;
        if (muted)
        {
            stopAll();
        }
    }

    bool AudioEngine::isMuted() const noexcept
    {
        return muted;
    }

    std::vector<std::uint8_t> AudioEngine::buildWavBytes(
        const std::vector<std::int16_t>& samples,
        std::uint32_t sampleRate,
        std::uint16_t channels
    )
    {
        const std::uint32_t dataBytes = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
        const std::uint32_t byteRate = sampleRate * channels * sizeof(std::int16_t);
        const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * sizeof(std::int16_t));

        std::vector<std::uint8_t> out;
        out.reserve(44 + dataBytes);

        appendTag(out, "RIFF");
        appendU32(out, 36 + dataBytes);
        appendTag(out, "WAVE");

        appendTag(out, "fmt ");
        appendU32(out, 16);
        appendU16(out, 1); // PCM
        appendU16(out, channels);
        appendU32(out, sampleRate);
        appendU32(out, byteRate);
        appendU16(out, blockAlign);
        appendU16(out, 16); // Bits per sample

        appendTag(out, "data");
        appendU32(out, dataBytes);

        const auto* raw = reinterpret_cast<const std::uint8_t*>(samples.data());
        out.insert(out.end(), raw, raw + dataBytes);
        return out;
    }

    bool AudioEngine::registerTone(
        const std::string& clipName,
        float frequencyHz,
        float durationSeconds,
        float endFrequencyHz,
        float gain
    )
    {
        if (clipName.empty() || frequencyHz <= 0.0f || durationSeconds <= 0.0f)
        {
            return false;
        }

        constexpr std::uint32_t kSampleRate = 22050;
        const std::size_t sampleCount = static_cast<std::size_t>(
            std::clamp(durationSeconds, 0.01f, 5.0f) * static_cast<float>(kSampleRate)
        );
        const float fEnd = (endFrequencyHz > 0.0f) ? endFrequencyHz : frequencyHz;
        const float amp = std::clamp(gain, 0.0f, 1.0f);

        std::vector<std::int16_t> samples;
        samples.reserve(sampleCount);

        double phase = 0.0;
        for (std::size_t i = 0; i < sampleCount; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(sampleCount);
            const float freq = frequencyHz + (fEnd - frequencyHz) * t;
            // Smooth attack and decay envelope prevents clicks.
            const float attack = std::min(1.0f, t * 25.0f);
            const float decay = 1.0f - t;
            const float env = attack * decay;

            phase += (2.0 * static_cast<double>(kPi) * static_cast<double>(freq)) /
                     static_cast<double>(kSampleRate);
            const double wave = std::sin(phase);
            const double value = wave * static_cast<double>(amp * env) * 32000.0;
            samples.push_back(static_cast<std::int16_t>(std::clamp(value, -32767.0, 32767.0)));
        }

        AudioClip clip;
        clip.name = clipName;
        clip.sampleRate = kSampleRate;
        clip.channels = 1;
        clip.wavBytes = buildWavBytes(samples, kSampleRate, 1);
        clip.samples = std::move(samples);

        clips[clipName] = std::move(clip);
        return true;
    }

    void AudioEngine::registerBuiltInSounds()
    {
        registerTone("click", 660.0f, 0.06f, 880.0f, 0.25f);
        registerTone("jump", 240.0f, 0.16f, 520.0f, 0.35f);
        registerTone("coin", 784.0f, 0.18f, 1318.0f, 0.45f);
        registerTone("hit", 190.0f, 0.24f, 65.0f, 0.55f);
        registerTone("win", 523.25f, 0.55f, 1046.5f, 0.5f);
        registerTone("lose", 311.13f, 0.50f, 120.0f, 0.5f);
    }

    bool AudioEngine::loadWavMemory(
        const std::string& clipName,
        const std::vector<std::uint8_t>& bytes,
        std::string* errorMessage
    )
    {
        auto fail = [errorMessage](const std::string& msg)
        {
            if (errorMessage != nullptr) *errorMessage = msg;
            return false;
        };

        if (clipName.empty())
        {
            return fail("Audio clip name cannot be empty.");
        }

        if (bytes.size() < 44)
        {
            return fail("WAV data is too small.");
        }

        if (std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
            std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        {
            return fail("Invalid RIFF/WAVE header.");
        }

        std::size_t offset = 12;
        bool hasFmt = false;
        bool hasData = false;
        std::uint16_t audioFormat = 0;
        std::uint16_t channels = 0;
        std::uint32_t sampleRate = 0;
        std::uint16_t bitsPerSample = 0;
        std::vector<std::int16_t> samples;

        while (offset + 8 <= bytes.size())
        {
            const std::uint8_t* chunkHeader = bytes.data() + offset;
            const std::uint32_t chunkSize = readU32(chunkHeader + 4);
            offset += 8;

            if (offset + chunkSize > bytes.size())
            {
                return fail("Truncated WAV chunk.");
            }

            if (std::memcmp(chunkHeader, "fmt ", 4) == 0 && chunkSize >= 16)
            {
                audioFormat = readU16(bytes.data() + offset);
                channels = readU16(bytes.data() + offset + 2);
                sampleRate = readU32(bytes.data() + offset + 4);
                bitsPerSample = readU16(bytes.data() + offset + 14);
                hasFmt = true;
            }
            else if (std::memcmp(chunkHeader, "data", 4) == 0)
            {
                if (!hasFmt)
                {
                    return fail("WAV data chunk encountered before fmt chunk.");
                }
                if (audioFormat != 1 || (channels != 1 && channels != 2) ||
                    (bitsPerSample != 8 && bitsPerSample != 16))
                {
                    return fail("Unsupported WAV format (requires 8/16-bit PCM mono/stereo).");
                }

                if (bitsPerSample == 16)
                {
                    const std::size_t count = chunkSize / 2;
                    samples.resize(count);
                    for (std::size_t i = 0; i < count; ++i)
                    {
                        samples[i] = static_cast<std::int16_t>(readU16(bytes.data() + offset + i * 2));
                    }
                }
                else
                {
                    samples.resize(chunkSize);
                    for (std::size_t i = 0; i < chunkSize; ++i)
                    {
                        const int centered = static_cast<int>(bytes[offset + i]) - 128;
                        samples[i] = static_cast<std::int16_t>(centered * 256);
                    }
                }
                hasData = true;
            }

            offset += chunkSize + (chunkSize & 1u);
        }

        if (!hasFmt || !hasData || samples.empty())
        {
            return fail("WAV file is missing required PCM data.");
        }

        AudioClip clip;
        clip.name = clipName;
        clip.sampleRate = sampleRate;
        clip.channels = channels;
        clip.wavBytes = buildWavBytes(samples, sampleRate, channels);
        clip.samples = std::move(samples);

        clips[clipName] = std::move(clip);
        if (errorMessage != nullptr) errorMessage->clear();
        return true;
    }

    bool AudioEngine::loadWavFile(
        const std::string& clipName,
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open())
        {
            if (errorMessage != nullptr)
            {
                *errorMessage = "Could not open WAV file: " + filepath;
            }
            return false;
        }

        const auto fileSize = file.tellg();
        if (fileSize <= 0)
        {
            if (errorMessage != nullptr) *errorMessage = "WAV file is empty.";
            return false;
        }

        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fileSize));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), fileSize))
        {
            if (errorMessage != nullptr) *errorMessage = "Failed to read WAV file.";
            return false;
        }

        return loadWavMemory(clipName, bytes, errorMessage);
    }

    bool AudioEngine::playClip(const std::string& clipName, float volume, AudioChannel channel)
    {
        if (!initialized)
        {
            return false;
        }

        const auto it = clips.find(clipName);
        if (it == clips.end())
        {
            return false;
        }

        const int chIdx = static_cast<int>(channel);
        const float chVol = (chIdx >= 0 && chIdx < 3) ? channelVolumes[chIdx] : 1.0f;
        const bool chMuted = (chIdx >= 0 && chIdx < 3) ? channelMuted[chIdx] : false;

        const float effectiveVolume = std::clamp(masterVolume * chVol * volume, 0.0f, 1.0f);
        ++totalPlayCount;
        lastPlayedClip = clipName;

        if (muted || chMuted || headless || effectiveVolume <= 0.001f)
        {
            return true;
        }

#ifdef _WIN32
        // Scale PCM copy when volume differs from 1.0 for clean WinMM playback.
        const AudioClip& clip = it->second;
        if (effectiveVolume < 0.99f)
        {
            std::vector<std::int16_t> scaled(clip.samples.size());
            for (std::size_t i = 0; i < clip.samples.size(); ++i)
            {
                scaled[i] = static_cast<std::int16_t>(
                    static_cast<float>(clip.samples[i]) * effectiveVolume
                );
            }
            static std::vector<std::uint8_t> activeBuffer;
            PlaySoundA(nullptr, nullptr, 0);
            activeBuffer = buildWavBytes(scaled, clip.sampleRate, clip.channels);
            PlaySoundA(
                reinterpret_cast<LPCSTR>(activeBuffer.data()),
                nullptr,
                SND_MEMORY | SND_ASYNC | SND_NODEFAULT
            );
        }
        else
        {
            PlaySoundA(
                reinterpret_cast<LPCSTR>(clip.wavBytes.data()),
                nullptr,
                SND_MEMORY | SND_ASYNC | SND_NODEFAULT
            );
        }
#endif
        return true;
    }

    void AudioEngine::stopAll()
    {
#ifdef _WIN32
        if (!headless)
        {
            PlaySoundA(nullptr, nullptr, 0);
        }
#endif
    }

    bool AudioEngine::hasClip(const std::string& clipName) const
    {
        return clips.find(clipName) != clips.end();
    }

    const AudioClip* AudioEngine::getClip(const std::string& clipName) const
    {
        const auto it = clips.find(clipName);
        return it != clips.end() ? &it->second : nullptr;
    }

    std::vector<std::string> AudioEngine::getClipNames() const
    {
        std::vector<std::string> names;
        names.reserve(clips.size());
        for (const auto& [name, _] : clips)
        {
            names.push_back(name);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    std::size_t AudioEngine::getTotalPlayCount() const noexcept
    {
        return totalPlayCount;
    }

    const std::string& AudioEngine::getLastPlayedClip() const noexcept
    {
        return lastPlayedClip;
    }
}
