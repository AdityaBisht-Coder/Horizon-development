/**
 * @file AudioSource.hpp
 * @brief Entity audio source component parameters.
 */
#pragma once

#include <string>

namespace horizon
{
    /// @brief Public struct AudioSource declared in AudioSource.hpp.
    struct AudioSource
    {
        bool enabled = false;
        std::string clipName;
        float volume = 0.7f;
        float pitch = 1.0f;
        bool loop = false;
        bool playOnStart = false;
    };
}
