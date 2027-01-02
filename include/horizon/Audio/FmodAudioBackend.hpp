/**
 * @file FmodAudioBackend.hpp
 * @brief Optional FMOD Studio IAudioBackend adapter (compiled only when HORIZON_ENABLE_FMOD=ON).
 */
#pragma once

#include "horizon/Audio/AudioBackend.hpp"

#include <memory>

namespace horizon
{
    // Optional FMOD Studio backend.
    // Public header intentionally contains ZERO FMOD includes or FMOD types (strict pimpl).
    // Requires CMake -DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path> to compile active backend.
    class FmodAudioBackend final : public IAudioBackend
    {
    public:
        FmodAudioBackend();
        ~FmodAudioBackend() override;

        FmodAudioBackend(const FmodAudioBackend&) = delete;
        FmodAudioBackend& operator=(const FmodAudioBackend&) = delete;

        [[nodiscard]] static bool isCompiledIn() noexcept;

        bool initialize(const AudioBackendConfig& config, std::string* outError = nullptr) override;
        void shutdown() override;

        [[nodiscard]] bool isInitialized() const noexcept override;
        [[nodiscard]] AudioBackendType getType() const noexcept override;
        [[nodiscard]] AudioBackendCapabilities getCapabilities() const noexcept override;
        [[nodiscard]] AudioBackendDiagnostics getDiagnostics() const override;

        void setMasterVolume(float volume) noexcept override;
        [[nodiscard]] float getMasterVolume() const noexcept override;
        void setMuted(bool muted) noexcept override;
        [[nodiscard]] bool isMuted() const noexcept override;

        void setListener(
            const Vec3& position,
            const Vec3& forward,
            const Vec3& up,
            const Vec3& velocity = Vec3(0.0f, 0.0f, 0.0f)
        ) noexcept override;

        bool loadBank(const std::string& bankPath, bool asyncLoad, std::string* outError = nullptr) override;
        bool unloadBank(const std::string& bankPath) override;
        void unloadAllBanks() override;
        [[nodiscard]] bool isBankLoaded(const std::string& bankPath) const override;

        bool loadClip(const std::string& clipName, const std::string& filepath, std::string* outError = nullptr) override;

        AudioEventHandle createEventInstance(const std::string& eventPath, std::string* outError = nullptr) override;
        bool startEvent(AudioEventHandle handle) override;
        bool stopEvent(AudioEventHandle handle, bool allowFadeOut = true) override;
        bool releaseEvent(AudioEventHandle handle) override;
        bool setEventParameter(AudioEventHandle handle, const std::string& paramName, float value) override;
        bool setEvent3DAttributes(
            AudioEventHandle handle,
            const Vec3& position,
            const Vec3& velocity = Vec3(0.0f, 0.0f, 0.0f)
        ) override;
        bool setEventVolume(AudioEventHandle handle, float volume) override;
        bool setEventPitch(AudioEventHandle handle, float pitch) override;
        bool setEventPaused(AudioEventHandle handle, bool paused) override;
        [[nodiscard]] bool isEventPlaying(AudioEventHandle handle) const noexcept override;
        [[nodiscard]] AudioEventDiagnostic getEventDiagnostic(AudioEventHandle handle) const noexcept override;

        AudioEventHandle playClipOrEvent(
            const std::string& name,
            float volume = 1.0f,
            float pitch = 1.0f,
            bool loop = false,
            bool spatial = false,
            const Vec3& position = Vec3(0.0f, 0.0f, 0.0f),
            std::string* outError = nullptr
        ) override;

        void update(float deltaTime) noexcept override;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
}
