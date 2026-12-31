#include "horizon/Audio/AudioEngine.hpp"

#include "horizon/Core/Math.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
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
            for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(tag[i]));
        }

        std::string lowerExt(const std::string& path)
        {
            std::string ext = std::filesystem::path(path).extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return ext;
        }

#ifdef _WIN32
        bool decodeWithMediaFoundation(
            const std::filesystem::path& path,
            std::vector<std::int16_t>& outSamples,
            std::uint32_t& outSampleRate,
            std::uint16_t& outChannels,
            std::string* errorMessage
        )
        {
            outSamples.clear();
            const HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            const bool didInitCom = SUCCEEDED(comHr);
            const HRESULT mfHr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
            if (FAILED(mfHr))
            {
                if (didInitCom) CoUninitialize();
                if (errorMessage) *errorMessage = "Media Foundation startup failed.";
                return false;
            }

            bool success = false;
            IMFSourceReader* reader = nullptr;
            IMFMediaType* partialType = nullptr;
            IMFMediaType* outType = nullptr;

            do
            {
                if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), nullptr, &reader)) || !reader)
                {
                    if (errorMessage) *errorMessage = "Media Foundation could not open audio file: " + path.string();
                    break;
                }
                reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
                if (FAILED(reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE)))
                {
                    if (errorMessage) *errorMessage = "No audio stream found in file.";
                    break;
                }

                if (FAILED(MFCreateMediaType(&partialType)) || !partialType) break;
                partialType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                partialType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
                partialType->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
                if (FAILED(reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, partialType)))
                {
                    if (errorMessage) *errorMessage = "Could not configure PCM output decoder.";
                    break;
                }
                if (FAILED(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &outType)) || !outType)
                {
                    if (errorMessage) *errorMessage = "Could not query decoded audio format.";
                    break;
                }

                UINT32 ch = 0, sr = 0, bps = 0;
                outType->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch);
                outType->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
                outType->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bps);
                if ((ch != 1 && ch != 2) || sr == 0 || bps != 16)
                {
                    if (errorMessage) *errorMessage = "Unsupported decoded PCM format (expected 16-bit mono/stereo).";
                    break;
                }
                outChannels = static_cast<std::uint16_t>(ch);
                outSampleRate = static_cast<std::uint32_t>(sr);

                constexpr std::size_t kMaxSamples = 44100ull * 2ull * 300ull; // 5 min stereo safety cap
                for (;;)
                {
                    DWORD flags = 0;
                    IMFSample* sample = nullptr;
                    const HRESULT hr = reader->ReadSample(
                        static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM),
                        0, nullptr, &flags, nullptr, &sample
                    );
                    if (FAILED(hr))
                    {
                        if (sample) sample->Release();
                        if (errorMessage) *errorMessage = "Media Foundation decode error.";
                        break;
                    }
                    if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
                    {
                        if (sample) sample->Release();
                        success = !outSamples.empty();
                        break;
                    }
                    if (sample)
                    {
                        IMFMediaBuffer* buffer = nullptr;
                        if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buffer)) && buffer)
                        {
                            BYTE* data = nullptr;
                            DWORD len = 0;
                            if (SUCCEEDED(buffer->Lock(&data, nullptr, &len)) && data && len >= 2)
                            {
                                const std::size_t count = static_cast<std::size_t>(len / 2);
                                if (outSamples.size() + count <= kMaxSamples)
                                {
                                    const auto* src = reinterpret_cast<const std::int16_t*>(data);
                                    outSamples.insert(outSamples.end(), src, src + count);
                                }
                                buffer->Unlock();
                            }
                            buffer->Release();
                        }
                        sample->Release();
                    }
                }
            } while (false);

            if (outType) outType->Release();
            if (partialType) partialType->Release();
            if (reader) reader->Release();
            MFShutdown();
            if (didInitCom) CoUninitialize();
            return success;
        }
#endif
    }

    AudioEngine::~AudioEngine()
    {
        shutdown();
    }

    bool AudioEngine::initialize(bool headlessMode)
    {
        if (initialized) return true;
        headless = headlessMode;
        {
            std::lock_guard<std::mutex> lock(mutex);
            voices.resize(kMaxVoices);
            for (auto& v : voices) v = ActiveVoice{};
        }
        {
            std::lock_guard<std::mutex> slock(statusMutex);
            lastErrorMessage.clear();
            outputDeviceName.clear();
        }
        lastErrorCode.store(0, std::memory_order_release);
        deviceOpen.store(false, std::memory_order_release);
        threadRunning.store(false, std::memory_order_release);
        startupComplete.store(false, std::memory_order_release);
        buffersSubmitted.store(0, std::memory_order_release);
        framesMixed.store(0, std::memory_order_release);
        lastOutputPeak.store(0.0f, std::memory_order_release);

        initialized = true;
        registerBuiltInSounds();
        if (!headless)
        {
            startMixerThread();
        }
        else
        {
            startupComplete.store(true, std::memory_order_release);
        }
        return true;
    }

    void AudioEngine::shutdown()
    {
        if (!initialized) return;
        stopMixerThread();
        {
            std::lock_guard<std::mutex> lock(mutex);
            voices.clear();
            clips.clear();
        }
        deviceOpen.store(false, std::memory_order_release);
        threadRunning.store(false, std::memory_order_release);
        initialized = false;
    }

    void AudioEngine::startMixerThread()
    {
#ifdef _WIN32
        stopThread.store(false, std::memory_order_release);
        startupComplete.store(false, std::memory_order_release);
        mixerThread = std::thread(&AudioEngine::mixerThreadMain, this);
        // Wait briefly for waveOutOpen + header preparation so callers immediately see accurate status/errors.
        std::unique_lock<std::mutex> slock(statusMutex);
        startupCv.wait_for(slock, std::chrono::milliseconds(1500), [this]() {
            return startupComplete.load(std::memory_order_acquire);
        });
#else
        {
            std::lock_guard<std::mutex> slock(statusMutex);
            lastErrorMessage = "No real-time audio backend compiled for this platform.";
        }
        lastErrorCode.store(1, std::memory_order_release);
        startupComplete.store(true, std::memory_order_release);
#endif
    }

    void AudioEngine::stopMixerThread()
    {
        stopThread.store(true, std::memory_order_release);
        if (mixerThread.joinable())
        {
            mixerThread.join();
        }
    }

    void AudioEngine::mixerThreadMain()
    {
#ifdef _WIN32
        auto setError = [this](const char* stage, MMRESULT mr) {
            char errBuf[256] = {};
            if (waveOutGetErrorTextA(mr, errBuf, static_cast<UINT>(sizeof(errBuf))) != MMSYSERR_NOERROR)
            {
                std::snprintf(errBuf, sizeof(errBuf), "Unknown Win32 WaveOut error");
            }
            lastErrorCode.store(static_cast<std::uint32_t>(mr), std::memory_order_release);
            {
                std::lock_guard<std::mutex> slock(statusMutex);
                lastErrorMessage = std::string(stage) + " failed (MMRESULT=" + std::to_string(mr) + "): " + errBuf;
            }
        };

        auto finishStartup = [this]() {
            {
                std::lock_guard<std::mutex> slock(statusMutex);
                startupComplete.store(true, std::memory_order_release);
            }
            startupCv.notify_all();
        };

        threadRunning.store(true, std::memory_order_release);

        const UINT numDevs = waveOutGetNumDevs();
        if (numDevs == 0)
        {
            lastErrorCode.store(MMSYSERR_NODRIVER, std::memory_order_release);
            {
                std::lock_guard<std::mutex> slock(statusMutex);
                lastErrorMessage = "No Windows WaveOut audio output devices found (waveOutGetNumDevs == 0).";
            }
            threadRunning.store(false, std::memory_order_release);
            finishStartup();
            return;
        }

        WAVEOUTCAPSA caps{};
        if (waveOutGetDevCapsA(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
        {
            std::lock_guard<std::mutex> slock(statusMutex);
            outputDeviceName = caps.szPname;
        }

        WAVEFORMATEX wfx{};
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = 2;
        wfx.nSamplesPerSec = kMixerSampleRate;
        wfx.wBitsPerSample = 16;
        wfx.nBlockAlign = static_cast<WORD>(wfx.nChannels * (wfx.wBitsPerSample / 8));
        wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

        HWAVEOUT hWaveOut = nullptr;
        const MMRESULT openRes = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL);
        if (openRes != MMSYSERR_NOERROR || hWaveOut == nullptr)
        {
            setError("waveOutOpen(WAVE_MAPPER)", openRes);
            threadRunning.store(false, std::memory_order_release);
            finishStartup();
            return;
        }

        // Capture the actual resolved device name if available.
        UINT devId = 0;
        if (waveOutGetID(hWaveOut, &devId) == MMSYSERR_NOERROR &&
            waveOutGetDevCapsA(devId, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
        {
            std::lock_guard<std::mutex> slock(statusMutex);
            outputDeviceName = caps.szPname;
        }

        constexpr std::size_t kBufCount = 4;
        constexpr std::size_t kFramesPerBuf = 1024;
        std::array<std::vector<std::int16_t>, kBufCount> pcmBufs;
        std::array<WAVEHDR, kBufCount> headers{};
        std::array<bool, kBufCount> prepared{};
        std::array<bool, kBufCount> submitted{};
        std::vector<float> mixFloat(kFramesPerBuf * 2, 0.0f);

        bool prepOk = true;
        for (std::size_t i = 0; i < kBufCount; ++i)
        {
            pcmBufs[i].assign(kFramesPerBuf * 2, 0);
            headers[i] = WAVEHDR{};
            headers[i].lpData = reinterpret_cast<LPSTR>(pcmBufs[i].data());
            headers[i].dwBufferLength = static_cast<DWORD>(pcmBufs[i].size() * sizeof(std::int16_t));
            const MMRESULT prepRes = waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            if (prepRes != MMSYSERR_NOERROR)
            {
                setError("waveOutPrepareHeader", prepRes);
                prepOk = false;
                break;
            }
            prepared[i] = true;
            submitted[i] = false;
        }

        if (!prepOk)
        {
            for (std::size_t i = 0; i < kBufCount; ++i)
            {
                if (prepared[i]) waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            }
            waveOutClose(hWaveOut);
            threadRunning.store(false, std::memory_order_release);
            finishStartup();
            return;
        }

        deviceOpen.store(true, std::memory_order_release);
        finishStartup();

        while (!stopThread.load(std::memory_order_acquire))
        {
            bool wroteAny = false;
            for (std::size_t i = 0; i < kBufCount; ++i)
            {
                // Submit unsubmitted buffers immediately! Win32 waveOutPrepareHeader() clears WHDR_DONE,
                // so previously checking !(dwFlags & WHDR_DONE) skipped ALL buffers forever.
                if (submitted[i] && !(headers[i].dwFlags & WHDR_DONE)) continue;

                mixStereoFrames(mixFloat.data(), kFramesPerBuf);
                float bufPeak = 0.0f;
                for (std::size_t s = 0; s < kFramesPerBuf * 2; ++s)
                {
                    const float clamped = std::clamp(mixFloat[s], -1.0f, 1.0f);
                    const float absVal = std::fabs(clamped);
                    if (absVal > bufPeak) bufPeak = absVal;
                    pcmBufs[i][s] = static_cast<std::int16_t>(clamped * 32767.0f);
                }
                lastOutputPeak.store(bufPeak, std::memory_order_release);

                const MMRESULT writeRes = waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
                if (writeRes != MMSYSERR_NOERROR)
                {
                    setError("waveOutWrite", writeRes);
                    continue;
                }
                submitted[i] = true;
                buffersSubmitted.fetch_add(1, std::memory_order_relaxed);
                framesMixed.fetch_add(kFramesPerBuf, std::memory_order_relaxed);
                wroteAny = true;
            }
            if (!wroteAny)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
            }
        }

        const MMRESULT resetRes = waveOutReset(hWaveOut);
        if (resetRes != MMSYSERR_NOERROR)
        {
            setError("waveOutReset", resetRes);
        }
        for (std::size_t i = 0; i < kBufCount; ++i)
        {
            if (prepared[i])
            {
                waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            }
        }
        waveOutClose(hWaveOut);
        deviceOpen.store(false, std::memory_order_release);
        threadRunning.store(false, std::memory_order_release);
#endif
    }

    bool AudioEngine::isInitialized() const noexcept { return initialized; }
    bool AudioEngine::isHeadless() const noexcept { return headless; }

    const char* AudioEngine::getBackendName() const noexcept
    {
        if (headless) return "Headless";
#ifdef _WIN32
        return deviceOpen.load(std::memory_order_acquire) ? "Win32 WaveOut" : "Win32 WaveOut (Unavailable)";
#else
        return "None (Headless)";
#endif
    }

    bool AudioEngine::isDeviceOpen() const noexcept
    {
        return deviceOpen.load(std::memory_order_acquire);
    }

    bool AudioEngine::isThreadRunning() const noexcept
    {
        return threadRunning.load(std::memory_order_acquire);
    }

    std::uint32_t AudioEngine::getLastErrorCode() const noexcept
    {
        return lastErrorCode.load(std::memory_order_acquire);
    }

    std::string AudioEngine::getLastErrorMessage() const
    {
        std::lock_guard<std::mutex> slock(statusMutex);
        return lastErrorMessage;
    }

    std::string AudioEngine::getOutputDeviceName() const
    {
        std::lock_guard<std::mutex> slock(statusMutex);
        return outputDeviceName;
    }

    std::uint64_t AudioEngine::getBuffersSubmittedCount() const noexcept
    {
        return buffersSubmitted.load(std::memory_order_relaxed);
    }

    std::uint64_t AudioEngine::getFramesMixedCount() const noexcept
    {
        return framesMixed.load(std::memory_order_relaxed);
    }

    float AudioEngine::getLastOutputPeak() const noexcept
    {
        return lastOutputPeak.load(std::memory_order_relaxed);
    }

    void AudioEngine::setMasterVolume(float volume) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        masterVolume = std::clamp(volume, 0.0f, 1.0f);
    }

    float AudioEngine::getMasterVolume() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        return masterVolume;
    }

    void AudioEngine::setChannelVolume(AudioChannel channel, float volume) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        const int idx = static_cast<int>(channel);
        if (idx >= 0 && idx < 3) channelVolumes[idx] = std::clamp(volume, 0.0f, 1.0f);
    }

    float AudioEngine::getChannelVolume(AudioChannel channel) const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        const int idx = static_cast<int>(channel);
        return (idx >= 0 && idx < 3) ? channelVolumes[idx] : 1.0f;
    }

    void AudioEngine::setChannelMuted(AudioChannel channel, bool isMuted) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        const int idx = static_cast<int>(channel);
        if (idx >= 0 && idx < 3) channelMuted[idx] = isMuted;
    }

    bool AudioEngine::isChannelMuted(AudioChannel channel) const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        const int idx = static_cast<int>(channel);
        return (idx >= 0 && idx < 3) ? channelMuted[idx] : false;
    }

    void AudioEngine::setMuted(bool isMuted) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        muted = isMuted;
        // Preserve active/looping voices while muted so unmuting cleanly resumes playback.
    }

    bool AudioEngine::isMuted() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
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
        appendTag(out, "RIFF"); appendU32(out, 36 + dataBytes); appendTag(out, "WAVE");
        appendTag(out, "fmt "); appendU32(out, 16); appendU16(out, 1);
        appendU16(out, channels); appendU32(out, sampleRate);
        appendU32(out, byteRate); appendU16(out, blockAlign); appendU16(out, 16);
        appendTag(out, "data"); appendU32(out, dataBytes);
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
        if (clipName.empty() || frequencyHz <= 0.0f || durationSeconds <= 0.0f) return false;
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
            const float env = std::min(1.0f, t * 25.0f) * (1.0f - t);
            phase += (2.0 * static_cast<double>(kPi) * static_cast<double>(freq)) / static_cast<double>(kSampleRate);
            const double value = std::sin(phase) * static_cast<double>(amp * env) * 32000.0;
            samples.push_back(static_cast<std::int16_t>(std::clamp(value, -32767.0, 32767.0)));
        }

        AudioClip clip;
        clip.name = clipName;
        clip.sampleRate = kSampleRate;
        clip.channels = 1;
        // Keep WAV header bytes only for tiny synthesized tones for legacy callers / tests.
        clip.wavBytes = buildWavBytes(samples, kSampleRate, 1);
        clip.samples = std::move(samples);

        std::lock_guard<std::mutex> lock(mutex);
        // Detach any active voice pointing to the replaced clip before overwriting.
        auto oldIt = clips.find(clipName);
        if (oldIt != clips.end())
        {
            for (auto& v : voices) if (v.clip == &oldIt->second) v.active = false;
        }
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
        auto fail = [errorMessage](const std::string& msg) {
            if (errorMessage != nullptr) *errorMessage = msg;
            return false;
        };
        if (clipName.empty()) return fail("Audio clip name cannot be empty.");
        if (bytes.size() < 44) return fail("WAV data is too small.");
        if (std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
            return fail("Invalid RIFF/WAVE header.");

        std::size_t offset = 12;
        bool hasFmt = false, hasData = false;
        std::uint16_t audioFormat = 0, channels = 0, bitsPerSample = 0;
        std::uint32_t sampleRate = 0;
        std::vector<std::int16_t> samples;

        while (offset + 8 <= bytes.size())
        {
            const std::uint8_t* ch = bytes.data() + offset;
            const std::uint32_t chunkSize = readU32(ch + 4);
            offset += 8;
            if (offset + chunkSize > bytes.size()) return fail("Truncated WAV chunk.");

            if (std::memcmp(ch, "fmt ", 4) == 0 && chunkSize >= 16)
            {
                audioFormat = readU16(bytes.data() + offset);
                channels = readU16(bytes.data() + offset + 2);
                sampleRate = readU32(bytes.data() + offset + 4);
                bitsPerSample = readU16(bytes.data() + offset + 14);
                hasFmt = true;
            }
            else if (std::memcmp(ch, "data", 4) == 0)
            {
                if (!hasFmt) return fail("WAV data chunk encountered before fmt chunk.");
                if (audioFormat != 1 || (channels != 1 && channels != 2) || (bitsPerSample != 8 && bitsPerSample != 16))
                    return fail("Unsupported WAV format (requires 8/16-bit PCM mono/stereo).");
                if (bitsPerSample == 16)
                {
                    const std::size_t count = chunkSize / 2;
                    samples.resize(count);
                    for (std::size_t i = 0; i < count; ++i)
                        samples[i] = static_cast<std::int16_t>(readU16(bytes.data() + offset + i * 2));
                }
                else
                {
                    samples.resize(chunkSize);
                    for (std::size_t i = 0; i < chunkSize; ++i)
                        samples[i] = static_cast<std::int16_t>((static_cast<int>(bytes[offset + i]) - 128) * 256);
                }
                hasData = true;
            }
            offset += chunkSize + (chunkSize & 1u);
        }

        if (!hasFmt || !hasData || samples.empty()) return fail("WAV file is missing required PCM data.");

        AudioClip clip;
        clip.name = clipName;
        clip.sampleRate = sampleRate;
        clip.channels = channels;
        // Do NOT keep duplicate wavBytes copy (saves 50% RAM per loaded WAV clip!).
        clip.samples = std::move(samples);

        std::lock_guard<std::mutex> lock(mutex);
        auto oldIt = clips.find(clipName);
        if (oldIt != clips.end())
        {
            for (auto& v : voices) if (v.clip == &oldIt->second) v.active = false;
        }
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
            if (errorMessage != nullptr) *errorMessage = "Could not open WAV file: " + filepath;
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

    bool AudioEngine::loadAudioFile(
        const std::string& clipName,
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        const std::string ext = lowerExt(filepath);
        if (ext == ".wav")
        {
            return loadWavFile(clipName, filepath, errorMessage);
        }
#ifdef _WIN32
        if (ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".wma" || ext == ".flac")
        {
            std::vector<std::int16_t> samples;
            std::uint32_t sampleRate = 0;
            std::uint16_t channels = 0;
            if (!decodeWithMediaFoundation(std::filesystem::path(filepath), samples, sampleRate, channels, errorMessage))
            {
                return false;
            }
            AudioClip clip;
            clip.name = clipName;
            clip.sampleRate = sampleRate;
            clip.channels = channels;
            clip.samples = std::move(samples);
            std::lock_guard<std::mutex> lock(mutex);
            auto oldIt = clips.find(clipName);
            if (oldIt != clips.end())
            {
                for (auto& v : voices) if (v.clip == &oldIt->second) v.active = false;
            }
            clips[clipName] = std::move(clip);
            if (errorMessage) errorMessage->clear();
            return true;
        }
#endif
        if (errorMessage) *errorMessage = "Unsupported audio format '" + ext + "'. Supported: .wav"
#ifdef _WIN32
            ", .mp3, .m4a, .aac, .wma, .flac"
#endif
            ".";
        return false;
    }

    bool AudioEngine::unloadClip(const std::string& clipName)
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = clips.find(clipName);
        if (it == clips.end()) return false;
        for (auto& v : voices)
        {
            if (v.clip == &it->second)
            {
                v.active = false;
                v.clip = nullptr;
            }
        }
        clips.erase(it);
        return true;
    }

    void AudioEngine::clearClips()
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& v : voices) { v.active = false; v.clip = nullptr; }
        clips.clear();
    }

    std::size_t AudioEngine::getTotalClipMemoryBytes() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::size_t total = 0;
        for (const auto& [_, c] : clips) total += c.memoryBytes();
        return total;
    }

    VoiceHandle AudioEngine::playClipEx(
        const std::string& clipName,
        float volume,
        AudioChannel channel,
        float pitch,
        bool loop
    )
    {
        if (!initialized) return kInvalidVoiceHandle;
        std::lock_guard<std::mutex> lock(mutex);
        const auto it = clips.find(clipName);
        if (it == clips.end()) return kInvalidVoiceHandle;

        ActiveVoice* slot = nullptr;
        for (auto& v : voices)
        {
            if (!v.active) { slot = &v; break; }
        }
        if (!slot && !voices.empty())
        {
            // Voice stealing: reuse oldest non-looping voice or slot 0.
            slot = &voices[0];
            for (auto& v : voices) { if (!v.loop) { slot = &v; break; } }
        }
        if (!slot) return kInvalidVoiceHandle;

        slot->handle = nextVoiceHandle++;
        slot->clip = &it->second;
        slot->framePosition = 0.0;
        slot->volume = std::clamp(volume, 0.0f, 1.0f);
        slot->pitch = std::clamp(pitch, 0.1f, 4.0f);
        slot->channel = channel;
        slot->loop = loop;
        slot->paused = false;
        slot->active = true;
        slot->spatial = false;

        ++totalPlayCount;
        lastPlayedClip = clipName;
        return slot->handle;
    }

    VoiceHandle AudioEngine::playClip3D(
        const std::string& clipName,
        const Vec3& sourcePosition,
        float volume,
        AudioChannel channel,
        float pitch,
        bool loop,
        float minDistance,
        float maxDistance
    )
    {
        const VoiceHandle h = playClipEx(clipName, volume, channel, pitch, loop);
        if (h == kInvalidVoiceHandle) return kInvalidVoiceHandle;
        std::lock_guard<std::mutex> lock(mutex);
        if (ActiveVoice* v = findVoiceLocked(h))
        {
            v->spatial = true;
            v->position = sourcePosition;
            v->minDistance = std::max(0.1f, minDistance);
            v->maxDistance = std::max(v->minDistance + 0.1f, maxDistance);
        }
        return h;
    }

    bool AudioEngine::playClip(const std::string& clipName, float volume, AudioChannel channel)
    {
        return playClipEx(clipName, volume, channel, 1.0f, false) != kInvalidVoiceHandle;
    }

    void AudioEngine::setListener(const Vec3& position, const Vec3& forward, const Vec3& up) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        listener.position = position;
        listener.forward = (forward.lengthSquared() > 1e-6f) ? forward.normalized() : Vec3(0.0f, 0.0f, -1.0f);
        listener.up = (up.lengthSquared() > 1e-6f) ? up.normalized() : Vec3(0.0f, 1.0f, 0.0f);
    }

    AudioListener AudioEngine::getListener() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        return listener;
    }

    AudioEngine::ActiveVoice* AudioEngine::findVoiceLocked(VoiceHandle handle) noexcept
    {
        if (handle == kInvalidVoiceHandle) return nullptr;
        for (auto& v : voices)
        {
            if (v.active && v.handle == handle) return &v;
        }
        return nullptr;
    }

    const AudioEngine::ActiveVoice* AudioEngine::findVoiceLocked(VoiceHandle handle) const noexcept
    {
        if (handle == kInvalidVoiceHandle) return nullptr;
        for (const auto& v : voices)
        {
            if (v.active && v.handle == handle) return &v;
        }
        return nullptr;
    }

    bool AudioEngine::setVoiceVolume(VoiceHandle handle, float volume) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->volume = std::clamp(volume, 0.0f, 1.0f);
        return true;
    }

    bool AudioEngine::setVoicePitch(VoiceHandle handle, float pitch) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->pitch = std::clamp(pitch, 0.1f, 4.0f);
        return true;
    }

    bool AudioEngine::setVoiceLooping(VoiceHandle handle, bool loop) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->loop = loop;
        return true;
    }

    bool AudioEngine::setVoicePosition(VoiceHandle handle, const Vec3& pos) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->position = pos;
        v->spatial = true;
        return true;
    }

    bool AudioEngine::pauseVoice(VoiceHandle handle) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->paused = true;
        return true;
    }

    bool AudioEngine::resumeVoice(VoiceHandle handle) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->paused = false;
        return true;
    }

    bool AudioEngine::stopVoice(VoiceHandle handle) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        ActiveVoice* v = findVoiceLocked(handle);
        if (!v) return false;
        v->active = false;
        v->clip = nullptr;
        return true;
    }

    bool AudioEngine::isVoicePlaying(VoiceHandle handle) const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        const ActiveVoice* v = findVoiceLocked(handle);
        return v != nullptr && !v->paused;
    }

    std::size_t AudioEngine::getActiveVoiceCount() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::size_t count = 0;
        for (const auto& v : voices) if (v.active && !v.paused) ++count;
        return count;
    }

    std::size_t AudioEngine::getPlayingVoiceCount() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (muted) return 0;
        std::size_t count = 0;
        for (const auto& v : voices)
        {
            if (!v.active || v.paused || !v.clip) continue;
            const int chIdx = static_cast<int>(v.channel);
            const bool chMuted = (chIdx >= 0 && chIdx < 3) ? channelMuted[chIdx] : false;
            if (!chMuted && v.volume > 1e-4f && masterVolume > 1e-4f) ++count;
        }
        return count;
    }

    void AudioEngine::stopAll()
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& v : voices)
        {
            v.active = false;
            v.clip = nullptr;
        }
    }

    void AudioEngine::computeStereoGainsLocked(const ActiveVoice& v, float& outLeft, float& outRight) const noexcept
    {
        const int chIdx = static_cast<int>(v.channel);
        const float chVol = (chIdx >= 0 && chIdx < 3) ? channelVolumes[chIdx] : 1.0f;
        const bool chMuted = (chIdx >= 0 && chIdx < 3) ? channelMuted[chIdx] : false;
        if (muted || chMuted)
        {
            outLeft = 0.0f; outRight = 0.0f; return;
        }
        float gain = masterVolume * chVol * v.volume;
        float pan = 0.0f; // -1 = full left, +1 = full right
        if (v.spatial)
        {
            const Vec3 toSrc = v.position - listener.position;
            const float dist = toSrc.length();
            if (dist >= v.maxDistance)
            {
                gain = 0.0f;
            }
            else if (dist > v.minDistance)
            {
                const float range = std::max(0.001f, v.maxDistance - v.minDistance);
                const float norm = (dist - v.minDistance) / range;
                const float att = (1.0f - norm);
                gain *= att * att;
            }
            if (dist > 1e-4f)
            {
                const Vec3 dir = toSrc * (1.0f / dist);
                const Vec3 right = listener.forward.cross(listener.up).normalized();
                pan = std::clamp(dir.dot(right), -1.0f, 1.0f);
            }
        }
        // Equal-power panning law.
        const float angle = (pan * 0.5f + 0.5f) * 1.57079632679f;
        outLeft = gain * std::cos(angle) * 1.41421356f;
        outRight = gain * std::sin(angle) * 1.41421356f;
    }

    void AudioEngine::mixStereoFrames(float* outInterleavedStereo, std::size_t frameCount) noexcept
    {
        if (!outInterleavedStereo || frameCount == 0) return;
        std::fill(outInterleavedStereo, outInterleavedStereo + frameCount * 2, 0.0f);

        std::lock_guard<std::mutex> lock(mutex);
        if (muted) return;

        for (auto& v : voices)
        {
            if (!v.active || v.paused || !v.clip || v.clip->channels == 0 || v.clip->sampleRate == 0) continue;
            const AudioClip& c = *v.clip;
            const std::size_t srcFrames = c.samples.size() / c.channels;
            if (srcFrames == 0) { v.active = false; continue; }

            float gainL = 0.0f, gainR = 0.0f;
            computeStereoGainsLocked(v, gainL, gainR);
            const double step = (static_cast<double>(c.sampleRate) / static_cast<double>(kMixerSampleRate)) * static_cast<double>(v.pitch);

            for (std::size_t f = 0; f < frameCount; ++f)
            {
                if (v.framePosition >= static_cast<double>(srcFrames))
                {
                    if (v.loop)
                    {
                        v.framePosition = std::fmod(v.framePosition, static_cast<double>(srcFrames));
                    }
                    else
                    {
                        v.active = false;
                        break;
                    }
                }
                const std::size_t i0 = static_cast<std::size_t>(v.framePosition);
                const std::size_t i1 = (i0 + 1 < srcFrames) ? (i0 + 1) : (v.loop ? 0 : i0);
                const float frac = static_cast<float>(v.framePosition - static_cast<double>(i0));

                float sL = 0.0f, sR = 0.0f;
                if (c.channels == 1)
                {
                    const float a = static_cast<float>(c.samples[i0]) / 32768.0f;
                    const float b = static_cast<float>(c.samples[i1]) / 32768.0f;
                    sL = sR = a + (b - a) * frac;
                }
                else
                {
                    const float aL = static_cast<float>(c.samples[i0 * 2 + 0]) / 32768.0f;
                    const float bL = static_cast<float>(c.samples[i1 * 2 + 0]) / 32768.0f;
                    const float aR = static_cast<float>(c.samples[i0 * 2 + 1]) / 32768.0f;
                    const float bR = static_cast<float>(c.samples[i1 * 2 + 1]) / 32768.0f;
                    sL = aL + (bL - aL) * frac;
                    sR = aR + (bR - aR) * frac;
                }

                outInterleavedStereo[f * 2 + 0] += sL * gainL;
                outInterleavedStereo[f * 2 + 1] += sR * gainR;
                v.framePosition += step;
            }
        }

        // Soft limiter to prevent harsh digital clipping when many voices overlap.
        for (std::size_t i = 0; i < frameCount * 2; ++i)
        {
            const float x = outInterleavedStereo[i];
            if (x > 1.0f || x < -1.0f) outInterleavedStereo[i] = std::tanh(x);
        }
    }

    bool AudioEngine::hasClip(const std::string& clipName) const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return clips.find(clipName) != clips.end();
    }

    const AudioClip* AudioEngine::getClip(const std::string& clipName) const
    {
        std::lock_guard<std::mutex> lock(mutex);
        const auto it = clips.find(clipName);
        return it != clips.end() ? &it->second : nullptr;
    }

    std::vector<std::string> AudioEngine::getClipNames() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::string> names;
        names.reserve(clips.size());
        for (const auto& [name, _] : clips) names.push_back(name);
        std::sort(names.begin(), names.end());
        return names;
    }

    std::size_t AudioEngine::getTotalPlayCount() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        return totalPlayCount;
    }

    const std::string& AudioEngine::getLastPlayedClip() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex);
        return lastPlayedClip;
    }
}
