#include "horizon/Audio/AudioBackend.hpp"
#include "horizon/Audio/BuiltInAudioBackend.hpp"
#include "horizon/Audio/FmodAudioBackend.hpp"

#include <algorithm>
#include <cctype>

namespace horizon
{
    bool parseAudioBackendType(const std::string& text, AudioBackendType& outType) noexcept
    {
        std::string lower = text;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (lower == "builtin" || lower == "built-in" || lower == "waveout" || lower == "default")
        {
            outType = AudioBackendType::BuiltIn;
            return true;
        }
        if (lower == "fmod" || lower == "fmodstudio" || lower == "fmod_studio")
        {
            outType = AudioBackendType::FMOD;
            return true;
        }
        return false;
    }

    bool AudioBackendFactory::isBackendAvailable(AudioBackendType type) noexcept
    {
        switch (type)
        {
        case AudioBackendType::BuiltIn: return true;
        case AudioBackendType::FMOD:    return FmodAudioBackend::isCompiledIn();
        default:                        return false;
        }
    }

    std::unique_ptr<IAudioBackend> AudioBackendFactory::create(AudioBackendType type, std::string* outError)
    {
        switch (type)
        {
        case AudioBackendType::BuiltIn:
            return std::make_unique<BuiltInAudioBackend>();
        case AudioBackendType::FMOD:
            if (!FmodAudioBackend::isCompiledIn())
            {
                if (outError)
                {
                    *outError =
                        "Requested audio backend 'FMOD' is not compiled into this build "
                        "(configure with -DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path>).";
                }
                return nullptr;
            }
            return std::make_unique<FmodAudioBackend>();
        default:
            if (outError) *outError = "Unknown audio backend type.";
            return nullptr;
        }
    }

    std::unique_ptr<IAudioBackend> AudioBackendFactory::createWithPolicy(
        const AudioBackendConfig& config,
        std::string* outError
    )
    {
        if (isBackendAvailable(config.type))
        {
            return create(config.type, outError);
        }
        if (config.allowFallbackToBuiltIn && config.type != AudioBackendType::BuiltIn)
        {
            if (outError)
            {
                *outError = "Requested audio backend '" + std::string(audioBackendTypeToString(config.type)) +
                            "' unavailable; falling back to BuiltIn by explicit policy.";
            }
            return create(AudioBackendType::BuiltIn, nullptr);
        }
        // Strict default: NEVER silently switch backends when caller explicitly requests FMOD.
        if (outError)
        {
            *outError = "Requested audio backend '" + std::string(audioBackendTypeToString(config.type)) +
                        "' is not available in this build and automatic fallback is disabled.";
        }
        return nullptr;
    }
}
